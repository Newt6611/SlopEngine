#include "engine/network/network_module.h"

#include "engine/ecs/pipeline.h"
#include "engine/modules/modules.h"

#include <steam/isteamnetworkingutils.h>
#include <steam/steamnetworkingsockets.h>

#include <algorithm>
#include <stdexcept>
#include <string>
#include <unordered_map>

namespace slop {
namespace {
using Peer = HSteamNetConnection;
using Change = SteamNetConnectionStatusChangedCallback_t;

SteamNetworkingConfigValue_t StatusCallback(FnSteamNetConnectionStatusChanged callback) {
    SteamNetworkingConfigValue_t option;
    option.SetPtr(k_ESteamNetworkingConfig_Callback_ConnectionStatusChanged,
                  reinterpret_cast<void*>(callback));
    return option;
}
} // namespace

struct NetworkModule::State {
    // RunCallbacks dispatches for the entire process, including other Flecs worlds.
    // Route by live handles so a queued callback never dereferences a destroyed world.
    inline static std::vector<State*> Endpoints;
    HSteamListenSocket Listener = k_HSteamListenSocket_Invalid;
    std::unordered_map<Peer, bool> Peers; // true after connection handshake
    std::vector<NetworkEvent> Pending, Current;

    State() {
        if (Endpoints.empty()) {
            SteamNetworkingErrMsg error{};
            if (!GameNetworkingSockets_Init(nullptr, error))
                throw std::runtime_error(error);
        }
        Endpoints.push_back(this);
    }

    ~State() {
        Stop();
        std::erase(Endpoints, this);
        if (Endpoints.empty())
            GameNetworkingSockets_Kill();
    }

    bool Idle() const { return !Listener && Peers.empty(); }

    void Stop() {
        auto* api = SteamNetworkingSockets();
        for (auto& entry : Peers)
            api->CloseConnection(entry.first, 0, nullptr, false);
        Peers.clear();
        if (Listener)
            api->CloseListenSocket(Listener);
        Listener = k_HSteamListenSocket_Invalid;
        Pending.clear();
        Current.clear();
    }

    static void OnStatus(Change* change) {
        const auto peer = change->m_hConn;
        const auto& info = change->m_info;
        auto* api = SteamNetworkingSockets();
        for (auto* endpoint : Endpoints) {
            if (info.m_eState == k_ESteamNetworkingConnectionState_Connecting &&
                info.m_hListenSocket && info.m_hListenSocket == endpoint->Listener) {
                if (api->AcceptConnection(peer) == k_EResultOK)
                    endpoint->Peers.emplace(peer, false);
                else
                    api->CloseConnection(peer, 0, nullptr, false);
                return;
            }
            auto it = endpoint->Peers.find(peer);
            if (it == endpoint->Peers.end())
                continue;
            if (info.m_eState == k_ESteamNetworkingConnectionState_Connected) {
                it->second = true;
                endpoint->Pending.push_back({NetworkEvent::Kind::Connected, peer});
            } else if (info.m_eState == k_ESteamNetworkingConnectionState_ClosedByPeer ||
                       info.m_eState == k_ESteamNetworkingConnectionState_ProblemDetectedLocally) {
                endpoint->Pending.push_back({.Type = NetworkEvent::Kind::Disconnected,
                                             .Peer = peer,
                                             .EndReason = info.m_eEndReason});
                endpoint->Peers.erase(it);
                api->CloseConnection(peer, 0, nullptr, false);
            }
            return;
        }
    }

    void Poll() {
        auto* api = SteamNetworkingSockets();
        api->RunCallbacks();
        Current.clear();
        Current.swap(Pending);
        for (auto [peer, connected] : Peers) {
            if (!connected)
                continue;
            // Bound work per peer per frame. GNS owns the remaining queued messages.
            for (int i = 0; i < 32; ++i) {
                SteamNetworkingMessage_t* raw = nullptr;
                if (api->ReceiveMessagesOnConnection(peer, &raw, 1) != 1)
                    break;
                const auto release = [](SteamNetworkingMessage_t* m) { m->Release(); };
                std::unique_ptr<SteamNetworkingMessage_t, decltype(release)> message(raw, release);
                if (message->m_cbSize < 2)
                    continue;
                const auto* bytes = static_cast<const std::uint8_t*>(message->m_pData);
                const auto type = static_cast<std::uint16_t>((bytes[0] << 8) | bytes[1]);
                Current.push_back({NetworkEvent::Kind::Message,
                                   peer,
                                   type,
                                   {bytes + 2, bytes + message->m_cbSize}});
            }
        }
    }
};

NetworkModule::NetworkModule(flecs::world& world) : state_(std::make_unique<State>()) {
    world.import<CoreModule>();
    world.system<>().kind<phase::BeginFrame>().run([](flecs::iter& it) {
        GuardCallback(it, [&] { it.world().get_mut<NetworkModule>().state_->Poll(); });
    });
}

NetworkModule::~NetworkModule() = default;

bool NetworkModule::Host(std::uint16_t port, std::string_view ip) {
    SteamNetworkingIPAddr address;
    if (!port || !state_->Idle() || !address.ParseString(std::string(ip).c_str()))
        return false;
    address.m_port = port;
    const auto option = StatusCallback(State::OnStatus);
    state_->Listener = SteamNetworkingSockets()->CreateListenSocketIP(address, 1, &option);
    return state_->Listener != k_HSteamListenSocket_Invalid;
}

std::uint16_t NetworkModule::ListeningPort() const {
    SteamNetworkingIPAddr address;
    if (!state_->Listener ||
        !SteamNetworkingSockets()->GetListenSocketAddress(state_->Listener, &address))
        return 0;
    return address.m_port;
}

bool NetworkModule::Join(std::string_view ip, std::uint16_t port) {
    SteamNetworkingIPAddr address;
    if (!port || !state_->Idle() || !address.ParseString(std::string(ip).c_str()))
        return false;
    address.m_port = port;
    const auto option = StatusCallback(State::OnStatus);
    auto peer = SteamNetworkingSockets()->ConnectByIPAddress(address, 1, &option);
    if (!peer)
        return false;
    state_->Peers.emplace(peer, false);
    return true;
}

void NetworkModule::Stop() { state_->Stop(); }

bool NetworkModule::Send(ConnectionId peer, std::uint16_t type,
                         std::span<const std::uint8_t> payload, Delivery delivery) {
    const auto it = state_->Peers.find(peer);
    if (it == state_->Peers.end() || !it->second ||
        payload.size() > k_cbMaxSteamNetworkingSocketsMessageSizeSend - 2)
        return false;
    std::vector<std::uint8_t> bytes(payload.size() + 2);
    bytes[0] = static_cast<std::uint8_t>(type >> 8);
    bytes[1] = static_cast<std::uint8_t>(type);
    std::ranges::copy(payload, bytes.begin() + 2);
    const int flags = delivery == Delivery::Reliable ? k_nSteamNetworkingSend_Reliable
                                                     : k_nSteamNetworkingSend_UnreliableNoNagle;
    return SteamNetworkingSockets()->SendMessageToConnection(peer, bytes.data(), bytes.size(),
                                                             flags, nullptr) == k_EResultOK;
}

std::optional<int> NetworkModule::PingMs(ConnectionId peer) const {
    SteamNetConnectionRealTimeStatus_t status{};
    if (!state_->Peers.contains(peer) ||
        SteamNetworkingSockets()->GetConnectionRealTimeStatus(peer, &status, 0, nullptr) !=
            k_EResultOK ||
        status.m_nPing < 0)
        return std::nullopt;
    return status.m_nPing;
}

std::span<const NetworkEvent> NetworkModule::Events() const { return state_->Current; }
} // namespace slop
