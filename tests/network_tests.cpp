#include "engine/ecs/pipeline.h"
#include "engine/network/network_module.h"

#include <chrono>
#include <iostream>
#include <stdexcept>
#include <thread>

using namespace slop;
using namespace std::chrono_literals;

namespace {
void Check(bool ok, const char* failure) {
    if (!ok)
        throw std::runtime_error(failure);
}

struct Endpoint {
    flecs::world World;
    NetworkModule& Net = Setup();
    ConnectionId Peer = 0;
    bool Received = false;
    bool Disconnected = false;

    NetworkModule& Setup() {
        World.import<NetworkModule>();
        return World.get_mut<NetworkModule>();
    }

    void Tick(bool host) {
        RunFrame(World, 1.f / 60);
        const std::vector<std::uint8_t> data{0, 255, 42};
        for (const auto& event : Net.Events()) {
            switch (event.Type) {
            case NetworkEvent::Kind::Connected:
                Check(!Peer, "unexpected second connection");
                Peer = event.Peer;
                if (!host)
                    Check(Net.Send(Peer, 0x1234, data), "reliable send failed");
                break;
            case NetworkEvent::Kind::Message:
                Check(Peer == event.Peer && event.MessageType == (host ? 0x1234 : 0xabcd) &&
                          event.Payload == data,
                      "wrong peer, message type or payload");
                Received = true;
                if (host)
                    Check(Net.Send(Peer, 0xabcd, data, Delivery::Unreliable), "reply failed");
                break;
            case NetworkEvent::Kind::Disconnected:
                Check(Peer == event.Peer && Received, "premature disconnect");
                Check(!Net.Send(Peer, 1, {}) && !Net.PingMs(Peer), "stale peer still valid");
                Disconnected = true;
                break;
            }
        }
    }
};
} // namespace

int main(int argc, char** argv) try {
    // No arguments exercises two worlds. Separate processes use the same assertions.
    const bool both = argc == 1;
    const bool host = both || (argc == 3 && std::string_view(argv[1]) == "--host");
    const bool client = both || (argc == 3 && std::string_view(argv[1]) == "--join");
    Check(host || client, "expected --host PORT or --join PORT");
    int port = both ? 27300 : std::stoi(argv[2]);
    Check(both || (port > 0 && port <= 65535), "invalid port");
    std::optional<Endpoint> server, player;
    if (host) {
        auto& net = server.emplace().Net;
        if (both) {
            while (port < 27320 && !net.Host(port))
                ++port;
            Check(port < 27320, "no available test port");
        } else {
            Check(net.Host(port), "listen failed");
        }
        port = net.ListeningPort();
        Check(port && !net.Join("127.0.0.1", port), "invalid host state");
        std::cout << "Listening on " << port << std::endl;
    }
    if (client) {
        auto& net = player.emplace().Net;
        Check(!net.Join("bad-ip", port) && net.Join("127.0.0.1", port), "join failed");
        Check(!net.Host(port), "client started listener");
    }
    const auto deadline = std::chrono::steady_clock::now() + 8s;
    while (std::chrono::steady_clock::now() < deadline) {
        if (server) {
            server->Tick(true);
            if (server->Disconnected) {
                server->Net.Stop();
                Check(!server->Net.ListeningPort(), "listener still active");
                // GNS releases the underlying UDP socket on its service thread.
                while (!server->Net.Host(port)) {
                    Check(std::chrono::steady_clock::now() < deadline, "restart timed out");
                    std::this_thread::sleep_for(10ms);
                }
                std::cout << "Client disconnected, host restarted\n";
                return 0;
            }
        }
        if (player) {
            player->Tick(false);
            if (player->Received) {
                if (auto ping = player->Net.PingMs(player->Peer)) {
                    std::cout << "Reply received, ping " << *ping << " ms\n";
                    player->Net.Stop();
                    player.reset();
                    if (!server)
                        return 0;
                }
            }
        }
        std::this_thread::sleep_for(2ms);
    }
    throw std::runtime_error("connection, message, ping or disconnect timed out");
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
