find_package(GameNetworkingSockets CONFIG REQUIRED)
add_library(slop_network STATIC network_module.cpp network_module.h)
slop_configure_target(slop_network)
target_link_libraries(slop_network PUBLIC engine PRIVATE GameNetworkingSockets::shared)
