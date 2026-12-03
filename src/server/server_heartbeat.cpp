#include "server/server_heartbeat.hpp"
#include "server/index_set_container.hpp"
#include "serializer/serializer.hpp"
#include "error_handler.hpp"
#include "lifetime.hpp"
#include <iostream>
#include <format>

#pragma region CONSTRUCTOR
HeartbeatServer::HeartbeatServer(ErrorHandler& errorHandler, Lifetime& lifetime, IoContext& ctx, std::shared_ptr<IndexSetContainer> clientIndexSet) : errorHandler{ errorHandler }, lifetime{ lifetime }, ctx{ ctx }, clientList{ clientList }, clientIndexSet{ clientIndexSet }, mainSocket{ ctx, UdpEndpoint(asio::ip::udp::v4(), SERVER_PORT) }, endpoint{ asio::ip::make_address("127.0.0.1"), SERVER_PORT }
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

#pragma region REFRESH
void HeartbeatServer::refresh()
{
	std::lock_guard<std::mutex> lock(mutex);
    globalTime = 0.f;
}
#pragma endregion

#pragma region READ
void HeartbeatServer::read()
{
    auto self{ shared_from_this() }; // Make sure the client is not unvalid when updating the async task
    mainSocket.async_receive_from(asio::buffer(buffer), endpoint, [self](ErrorCode error, size_t length)
        {
            if (!self->isRunning()) return;

            // Check when the client receive a packet
            if (!error && length > 0)
            {
                // Fill the stream byte with the buffer received
                byte_stream stream(self->buffer.begin(), self->buffer.begin() + length);
                Serializer s{ stream };

				// Read the data
                COMMAND_TYPE type = s.read<COMMAND_TYPE>();
				uint64_t id = s.read<uint64_t>();

                // Refresh the server
                if (type == COMMAND_TYPE::REFRESH)
                {
					// Check if the packet came from a client in the list
					if (self->clientIndexSet->contains(id))
                        self->refresh();
                }

                self->read();
            }
            else if (error) // Check if an error occured
            {
				if (error != asio::error::eof) // There is a problem with the packet
				{
					self->errorHandler.showError(error.message(), false);
					std::cout << "ERROR: " << error.message() << std::endl;
				}
            }
        });
}
#pragma endregion

#pragma region UPDATE
void HeartbeatServer::update()
{
	if (!running) return;

	// Update the global time
	float dt = timer.tick();
	globalTime += dt;

	// Close the program if there is no more refresh from any client
	if (globalTime > expirationTime)
	{
		lifetime.destroy();
	}
}
#pragma endregion


