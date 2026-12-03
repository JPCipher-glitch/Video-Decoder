#include "server/server_debug.hpp"
#include "server/challenge_generator.hpp"

#include "video/packets/video_packets.hpp"
#include "video/packets/video_packet_load.hpp"
#include "video/packets/video_packet_close.hpp"
#include "serializer/serializer.hpp"
#include "lifetime.hpp"
#include "error_handler.hpp"

#include <conio.h>
#include <iostream>
#include <fstream>
#include <sstream>
#include <iomanip>

#pragma region CONSTRUCTOR
DebugClient::DebugClient(Lifetime& lifetime, ErrorHandler& errorHandler) : lifetime(lifetime), errorHandler(errorHandler), socket{ctx}, resolver{ctx}
{
    // Fill the map
    callMap.emplace("LOAD", [this](Serializer& s, std::stringstream& stream) { loadVideo(s, stream); });
    callMap.emplace("CLOSE", [this](Serializer& s, std::stringstream& stream) { closeVideo(s, stream); });

    // Fill the command map
    commandMap.emplace("--name", [this](std::stringstream& stream, IPacket* p)
        {
            stream >> std::quoted(p->name); 
            p->name = p->name.empty() ? "Dewey & Della - Singing" : p->name;
        });
    commandMap.emplace("--path", [this](std::stringstream& stream, IPacket* p)
        {
            if (PacketLoad* packet = dynamic_cast<PacketLoad*>(p))
            {
                stream >> std::quoted(packet->path);
                packet->path = packet->path.empty() ? "placeholders/ducktales" : packet->path;
            }
        });
    commandMap.emplace("--video-format", [this](std::stringstream& stream, IPacket* p)
        {
            if (PacketLoad* packet = dynamic_cast<PacketLoad*>(p))
            {
                stream >> std::quoted(packet->videoFormat);
                packet->videoFormat = packet->videoFormat.empty() || packet->videoFormat.front() != '.' ? ".mp4" : packet->videoFormat;
            }
        });
    commandMap.emplace("--audio-format", [this](std::stringstream& stream, IPacket* p)
        {
            if (PacketLoad* packet = dynamic_cast<PacketLoad*>(p))
            {
                stream >> std::quoted(packet->audioFormat);
                packet->audioFormat = packet->audioFormat.empty() || packet->audioFormat.front() != '.' ? ".wav" : packet->audioFormat;
            }
        });
    commandMap.emplace("--frame-format", [this](std::stringstream& stream, IPacket* p)
        {
            if (PacketLoad* packet = dynamic_cast<PacketLoad*>(p))
            {
                stream >> std::quoted(packet->frameFormat);
                packet->frameFormat = packet->frameFormat.empty() || packet->frameFormat.front() != '.' ? ".jpg" : packet->frameFormat;
            }
        });

    commandMap.emplace("--width", [this](std::stringstream& stream, IPacket* p)
        {
            if (PacketLoad* packet = dynamic_cast<PacketLoad*>(p))
            {
                unsigned int width;
                stream >> width;
                packet->width = static_cast<uint16_t>(width);
            }
        });
    commandMap.emplace("--height", [this](std::stringstream& stream, IPacket* p)
        {
            if (PacketLoad* packet = dynamic_cast<PacketLoad*>(p))
            {
                unsigned int height;
                stream >> height;
                packet->height = static_cast<uint16_t>(height);
            }
        });
    commandMap.emplace("--fps", [this](std::stringstream& stream, IPacket* p)
        {
            if (PacketLoad* packet = dynamic_cast<PacketLoad*>(p))
            {
                unsigned int fps;
                stream >> fps;
                packet->fps = static_cast<uint8_t>(fps);
            }
        });

    // Display Banner
    //displayBanner();
}
#pragma endregion

#pragma region DESTRUCTOR
DebugClient::~DebugClient()
{
    // Ask to the task to stop
    running = false;
    socket.close();
    task.request_stop();
    ctx.stop();
}
#pragma endregion

#pragma region BANNER
void DebugClient::displayBanner()
{
    // Load the ascii file
    std::ifstream file("_resources/clapperboard-ascii.txt");

    // Get all the lines & display them
    std::string line;
    while (std::getline(file, line))
    {
        std::cout << line << '\n';
    }
}
#pragma endregion


#pragma region RUN
void DebugClient::run()
{
    // Create the connection between the debug client & the server
    ResultType endpoints = resolver.resolve("127.0.0.1", std::to_string(SERVER_PORT));
    asio::connect(socket, endpoints);

    // Launch the reading task
    read();

    // Create the task to execute the main context
    contextTask = std::jthread([this]
    {
        ctx.run();
    });

    // Create the task to manage the packet transfer
    task = std::jthread([this](std::stop_token stopToken)
    {
        handlerTask(stopToken);
    });
}
#pragma endregion


#pragma region COMMANDS
#pragma region LOAD
void DebugClient::loadVideo(Serializer& s, std::stringstream& ss)
{
    PacketLoad packet{};
    packet.timePoint = std::chrono::duration<float>(std::chrono::steady_clock::now().time_since_epoch()).count(); // Get the last time point to display after the sending packet duration

    // Extract each commands
    std::string command;
    while (ss >> command)
    {
        if (commandMap.contains(command))
            commandMap[command](ss, &packet);
        else
            errorHandler.showWarning(std::format("This sub-command name is invalid: {}", command), false);
    }

    // Make sure the name & the path is not invalid
    packet.name = packet.name.empty() ? "Dewey & Della - Singing" : packet.name;
    packet.path = packet.path.empty() ? "placeholders/ducktales" : packet.path;

    s.write(COMMAND_TYPE::LOAD);
    s.write(packet.timePoint);

    s.writeString(packet.name);
    s.writeString(packet.path);
    s.writeString(packet.frameFormat);
    s.writeString(packet.audioFormat);
    s.writeString(packet.videoFormat);

    s.write(packet.width);
    s.write(packet.height);
    s.write(packet.fps);

    s.write(packet.audioSampleRate);
    s.write(packet.audioChannels);
    s.write(packet.audioQuality);
}
#pragma endregion

#pragma region CLOSE
void DebugClient::closeVideo(Serializer& s, std::stringstream& ss)
{
    PacketClose packet{};
    packet.timePoint = std::chrono::duration<float>(std::chrono::steady_clock::now().time_since_epoch()).count(); // Get the last time point to display after the sending packet duration

    // Extract each commands
    std::string command;
    while (ss >> command)
    {
        if (commandMap.contains(command))
            commandMap[command](ss, &packet);
        else
            errorHandler.showWarning(std::format("This sub-command name is invalid: {}", command), false);
    }

    // Make sure the name is not invalid
    packet.name = packet.name.empty() ? "Dewey & Della - Singing" : packet.name;

    s.write(COMMAND_TYPE::CLOSE);
    s.write(packet.timePoint);
    s.writeString(packet.name);
}
#pragma endregion


void DebugClient::sendPacket(const std::string& name, std::stringstream& ss)
{
    // Get the command name
    command = name;

    // Serialize the data content
    Serializer s{};
    callMap[command](s, ss);

    // Send the new stream data to the server
    std::shared_ptr<byte_stream> stream = std::make_shared<byte_stream>(s.returnStream());
    asio::async_write(socket, asio::buffer(*stream), [stream, this](const asio::error_code& error, std::size_t bytes)
        {
            if (error)
            {
                errorHandler.showWarning(std::format("ERROR: {}", error.message()), false);
                std::cerr << "ERROR: " << error.message() << '\n';
            }
        });
}
#pragma endregion

#pragma region PASSWORD
void DebugClient::writePassword(const std::string& challenge)
{
    // Generate HMAC
    std::shared_ptr<byte_stream> hmac = std::make_shared<byte_stream>(generateHMAC(password, challenge));

    // Send HMAC to server
    asio::async_write(socket, asio::buffer(*hmac), [hmac, this](const asio::error_code& error, std::size_t bytes)
        {
            if (error)
                std::cerr << "ERROR: " << error.message() << '\n';
        });
}
#pragma endregion

#pragma region READ
void DebugClient::read()
{
    auto self = shared_from_this();
    socket.async_read_some(asio::buffer(buffer), [self](ErrorCode error, size_t length)
        {
            if (!self->running) return;

            // Check when the client receive a packet
            if (!error && length > 0)
            {
                // Fill the stream byte with the buffer received
                byte_stream stream(self->buffer.begin(), self->buffer.begin() + length);
                if (self->running)
                {
                    // Send the password to the server
                    Serializer s{ stream };
                    std::string challenge = s.readString();
                    // Lock the mutex to prevent data race
                    std::lock_guard<std::mutex> lock(self->readingMutex);
                    self->writePassword(challenge);
                }

                self->read();
            }
            else if (error) // Check if an error occured
            {
                if (error != asio::error::eof) // There is a problem with the client
                {
                    self->errorHandler.showError(error.message(), false);
                    std::cout << "ERROR: " << error.message() << std::endl;
                }
                else
                {
                    std::cout << "Disconnected from the server.\n";
                }
            }
        });
}
#pragma endregion

#pragma region HANDLER
void DebugClient::handlerTask(std::stop_token stopToken)
{
    std::lock_guard lock(mutex); // Lock the others threads
    while (!stopToken.stop_requested()) // Execute while the server is still existing
    {
        // Check if a key has been pressed. Used to clean the task if you've not yet typing
        if (_kbhit())
        {
            std::string input;
            std::getline(std::cin, input);

            std::stringstream ss(input);
            std::string command;

            ss >> command;

            // Check if the command is valid
            if (command == "QUIT")
                lifetime.destroy();
            else if (callMap.contains(command))
                sendPacket(command, ss);
            else
            {
                errorHandler.showWarning(std::format("This command name is invalid: {}", command), false);
                std::cerr << "INVALID COMMAND: " << command << std::endl;
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
}
#pragma endregion