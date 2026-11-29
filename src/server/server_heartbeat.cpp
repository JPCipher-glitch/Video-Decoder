#include "server/server_heartbeat.hpp"
#include "error_handler.hpp"
#include <iostream>

#pragma region CONSTRUCTOR
HeartbeatServer::HeartbeatServer(ErrorHandler& errorHandler, IoContext& ctx, std::vector<std::shared_ptr<ClientStuff>>& clientList) : errorHandler{ errorHandler }, ctx{ ctx }, clientList{ clientList }, mainSocket{ ctx, UdpEndpoint(asio::ip::udp::v4(), SERVER_PORT) }
{
    std::cout << "Heartbeat is launched...\n";
}
#pragma endregion

#pragma region DESTRUCTOR
HeartbeatServer::~HeartbeatServer()
{
    running = false;
}
#pragma endregion

#pragma region UPDATE
void HeartbeatServer::update()
{
}
#pragma endregion


