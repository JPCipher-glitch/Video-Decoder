#include "server/server_main.hpp"
#include "serializer/serializer.hpp"
#include "server/server_client.hpp"
#include "observer.hpp"
#include "error_handler.hpp"

#include <iostream>

#pragma region CONSTRUCTOR
MainServer::MainServer(ErrorHandler& errorHandler, std::vector<IObserver*> obsList) : errorHandler{ errorHandler }
{
    // Create command server
    commandServer = std::make_shared<CommandServer>(errorHandler, ctx, clientList);
    commandServer->accept();
    // Attach all observers to the command server
    for (auto& obs : obsList)
    {
        commandServer->attach(obs);
    }

    // Create heartbeat server
    heartbeatServer = std::make_shared<HeartbeatServer>(errorHandler, ctx, clientList);
}
#pragma endregion

#pragma region DESTRUCTOR
MainServer::~MainServer()
{
    commandServer.reset();
    ctx.stop();
}
#pragma endregion

#pragma region RUN
void MainServer::run()
{
    std::cout << "Server is listening...\n";
    // Run the task launched with the context
    task = std::jthread([this]
    {
        ctx.run();
    });
}
#pragma endregion

#pragma region UPDATE
void MainServer::update()
{
    // Execute the command server
    commandServer->update();
}
#pragma endregion


