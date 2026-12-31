#pragma once

#include <flecs.h>

#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace slop {

using ConnectionId = std::uint32_t;
enum class Delivery { Reliable, Unreliable };

struct NetworkEvent {
    enum class Kind { Connected, Disconnected, Message };
    Kind Type;
    ConnectionId Peer;
    std::uint16_t MessageType = 0;
    std::vector<std::uint8_t> Payload{};
    int EndReason = 0;
};

// One endpoint per world. Use all worlds on the same game thread.
class NetworkModule {
public:
    explicit NetworkModule(flecs::world& world);
    ~NetworkModule();
    NetworkModule(const NetworkModule&) = delete;
    NetworkModule& operator=(const NetworkModule&) = delete;

    // Host requires a nonzero UDP port. Join starts an asynchronous connection.
    [[nodiscard]] bool Host(std::uint16_t port, std::string_view ip = "127.0.0.1");
    [[nodiscard]] std::uint16_t ListeningPort() const;
    [[nodiscard]] bool Join(std::string_view ip, std::uint16_t port);
    void Stop();

    [[nodiscard]] bool Send(ConnectionId peer, std::uint16_t type,
                            std::span<const std::uint8_t> payload,
                            Delivery delivery = Delivery::Reliable);
    [[nodiscard]] std::optional<int> PingMs(ConnectionId peer) const;
    // Replaced at BeginFrame. Stop also clears the current batch.
    [[nodiscard]] std::span<const NetworkEvent> Events() const;

private:
    struct State;
    std::unique_ptr<State> state_;
};

} // namespace slop
