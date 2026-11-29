#include "server/server_client.hpp"
#include "server/server_command.hpp"
#include "serializer/serializer.hpp"
#include "video/video_packets.hpp"
#include "error_handler.hpp"
#include <iostream>

#pragma region CONSTRUCTOR
ClientStuff::ClientStuff(TcpSocket&& socket) : socket(std::move(socket)) {}
#pragma endregion

#pragma region READ
void ClientStuff::read(std::weak_ptr<CommandServer> c)
{
    auto self{ shared_from_this() }; // Make sure the client is not unvalid when updating the async task
    socket.async_read_some(asio::buffer(buffer), [this, self, c](ErrorCode error, size_t length)
        {
            std::shared_ptr<CommandServer> command = c.lock();
            if (!command) return;
            if (!command->isRunning()) return;

            // Check when the client receive a packet
            if (!error && length > 0)
            {
                // Fill the stream byte with the buffer received
                byte_stream stream(buffer.begin(), buffer.begin() + length);

                // Check if the client was authenticated, else restrict the access to the server
                if (!authenticated)
                {
                    if (command->isRunning())
                    {
                        // Create the packet and send it to the video manager
                        std::unique_ptr<IPacket> packet = command->receivePacket(stream);
                        {
                            std::lock_guard<std::mutex> lock(command->packetMutex);
                            command->packetQueue.push(std::move(packet));
                        }
                    }
                }
                else
                {
                    command->errorHandler.showError("<span style='color:#FF5C5F;'>Access Denied</span><br>Please enter the password to connect to the server.", false);
                }

                read(command);
            }
            else if (error) // Check if an error occured
            {
                if (error != asio::error::eof) // There is a problem with the client
                {
                    command->errorHandler.showError(error.message(), false);
                    std::cout << "ERROR: " << error.message() << std::endl;
                }
                else // The client disconnected safely
                    toRemove = true;
            }
        });
}
#pragma endregion

#pragma region WRITE
void ClientStuff::writePassword()
{
    // Create the challenge to send to the client
    std::random_device rd;
    std::string nonce = std::to_string(rd()) + std::to_string(rd());

    // Serialize the data content
    Serializer s{};
    s.writeString(nonce);

    // Send it to the client
    std::shared_ptr<byte_stream> stream = std::make_shared<byte_stream>(s.returnStream());
    asio::async_write(socket, asio::buffer(*stream),
        [stream, this](const asio::error_code& error, std::size_t bytes)
        {
            if (error)
            {
                std::cerr << "ERROR: " << error.message() << '\n';
            }
        });
}
#pragma endregion