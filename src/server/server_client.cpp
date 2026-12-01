#include "server/server_client.hpp"
#include "server/server_command.hpp"
#include "server/challenge_generator.hpp"
#include "serializer/serializer.hpp"
#include "video/packets/video_packets.hpp"
#include "error_handler.hpp"

#include <iostream>
#include <random>
#include <openssl/rand.h>

#pragma region CONSTRUCTOR
ClientStuff::ClientStuff(TcpSocket&& socket) : socket(std::move(socket)) {}
#pragma endregion

#pragma region DESTRUCTOR
ClientStuff::~ClientStuff()
{
	socket.close();
}
#pragma endregion

#pragma region CHALLENGE
std::string ClientStuff::generateChallenge()
{
	// Generate 32 random bytes
    std::array<unsigned char, 32> randomBytes{};
    RAND_bytes(randomBytes.data(), static_cast<int>(randomBytes.size()));

    static constexpr char hex[] = "0123456789ABCDEF";
    // Convert the random bytes into a hexadecimal string
    std::string nonce;
    for (unsigned char byte : randomBytes)
    {
        nonce += hex[byte >> 4];
        nonce += hex[byte & 0x0F];
    }

	return nonce;
}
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
                if (authenticated)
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
					// Generate the HMAC to compare with the one received from the client
                    byte_stream expected = generateHMAC(password, challengeBuffer);
					// Compare the received HMAC with the expected one
					if (CRYPTO_memcmp(stream.data(), expected.data(), expected.size()) == 0) // Connect the client to the server
					{
						authenticated = true;
                        std::cerr << "Connected to the server.\n";
                        command->errorHandler.showInfo("<span style='color:#5CFF9C;'>Connected to the server</span><br>You can enter your first command 🎊", false);
					}
                    else // Refuse the client
                    {
                        toRemove = true;
                        std::cerr << "Fail to connect to the server.\n";
                        command->errorHandler.showError("<span style='color:#FF5C5F;'>Access Denied</span><br>You are not authorized to connect to the server.", false);
                        return;
                    }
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
    challengeBuffer = generateChallenge();

    // Serialize the data content
    Serializer s{};
    s.writeString(challengeBuffer);

    // Send it to the client
    std::shared_ptr<byte_stream> stream = std::make_shared<byte_stream>(s.returnStream());
    asio::async_write(socket, asio::buffer(*stream), [stream, this](const asio::error_code& error, std::size_t bytes)
        {
            if (error)
            {
                std::cerr << "ERROR: " << error.message() << '\n';
            }
        });
}
#pragma endregion