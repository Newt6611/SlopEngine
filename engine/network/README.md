# Slop networking

`slop_network` is an optional Flecs module using the shared build of
[Valve GameNetworkingSockets](https://github.com/ValveSoftware/GameNetworkingSockets).
It provides direct IP connections. Games own the local host player, authority,
replication, validation and message schemas.

## Build

Install OpenSSL, Protobuf and a matching protoc. From the Slop root, after
the normal submodule setup, build the tested GNS revision in a separate tree.

```sh
git clone https://github.com/ValveSoftware/GameNetworkingSockets.git build/gns-src
git -C build/gns-src checkout 27706bd740db333167f4c6b7f7bf7723479f8aaa
cmake -S build/gns-src -B build/gns-build -DCMAKE_BUILD_TYPE=Release \
  -DBUILD_SHARED_LIB=ON -DBUILD_STATIC_LIB=OFF -DENABLE_ICE=OFF \
  -DCMAKE_INSTALL_PREFIX="$PWD/build/gns"
cmake --build build/gns-build --target install -j6
cmake -S . -B build -DSLOP_BUILD_NETWORK=ON -DCMAKE_PREFIX_PATH="$PWD/build/gns"
cmake --build build --target slop_network_tests -j6
ctest --test-dir build -R '^slop\.network$' --output-on-failure
```

For Homebrew with multiple OpenSSL versions, pass
`-DOPENSSL_ROOT_DIR="$(brew --prefix openssl@3)"` to both configure commands.
The module is off by default. When consuming Slop from a game, set the same
network option and GNS prefix on the game's CMake configure command and add
`target_link_libraries(my_game PRIVATE slop_network)`. The GNS shared library
and its runtime dependencies must be available when launching the game.

## Test two processes

Run each command in a separate terminal, starting the client within eight
seconds. Both processes exit after the exchange. The test sends a reliable
request, checks an unreliable reply and ping, disconnects and reopens the port.

```sh
build/slop_network_tests --host 27015
build/slop_network_tests --join 27015
```

## Use

```cpp
#include "engine/network/network_module.h"

world.import<slop::NetworkModule>();
auto& net = world.get_mut<slop::NetworkModule>();
bool started = isHost ? net.Host(27015) : net.Join("127.0.0.1", 27015);
```

Check `started` for immediate failure. Wait for a `Connected` event before
sending. The listener accepts incoming connections automatically and defaults
to loopback. Pass an explicit local interface IP as the second argument to
`Host` for a trusted LAN. This module does not authenticate players.

Call Slop's usual `RunFrame` on the same game thread for all worlds. In Gameplay,
iterate `net.Events()` to read `Connected`, `Message` and `Disconnected` events.
The batch lasts until the next BeginFrame or Stop. Copy any payload you need
later. Peer IDs are local to a connection and should not be used as player IDs.

`net.Send(peer, type, bytes, delivery)` returns whether GNS accepted the send.
Each message starts with a big-endian 16-bit type followed by the game's bytes.
Delivery defaults to reliable. Use `slop::Delivery::Unreliable` for replaceable
snapshots. `net.PingMs(peer)` is empty until a measurement is available.
`net.Stop()` closes the endpoint and clears events without flushing pending
sends. GNS can take a moment to release a port before the next Host call.
