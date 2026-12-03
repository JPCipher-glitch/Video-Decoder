#include "server/server_command.hpp"
#include "server/index_set_container.hpp"
#include "video/packets/video_packets.hpp"
#include "video/packets/video_packet_load.hpp"
#include "video/packets/video_packet_close.hpp"
#include "serializer/serializer.hpp"
#include "error_handler.hpp"

#include <iostream>

#pragma region CONSTRUCTOR
CommandServer::CommandServer(ErrorHandler& errorHandler, IoContext& ctx, std::vector<std::shared_ptr<ClientStuff>>& clientList, std::shared_ptr<IndexSetContainer> clientIndexSet) : errorHandler{ errorHandler }, ctx{ ctx }, clientList{ clientList }, clientIndexSet{ clientIndexSet }, mainSocket{ ctx }, acceptor{ ctx, TcpEndpoint(asio::ip::tcp::v4(), SERVER_PORT) }
{
    // Fill the map
    callMap[COMMAND_TYPE::LOAD] = [this](Serializer& s) { return loadVideo(s); };
    callMap[COMMAND_TYPE::CLOSE] = [this](Serializer& s) { return closeVideo(s); };
}
#pragma endregion

#pragma region DESTRUCTOR
CommandServer::~CommandServer()
{
    running = false;
    acceptor.close();
    mainSocket.close();
}
#pragma endregion

#pragma region ACCEPT
void CommandServer::accept()
{
    auto self = shared_from_this();
    acceptor.async_accept([this, self](ErrorCode error, TcpSocket socket)
    {
        if (!running) return;

        // Add the new client if there is no error during the process
        if (!error)
        {
            // Create the client
            std::shared_ptr<ClientStuff> client = std::make_shared<ClientStuff>(ctx, std::move(socket));
            client->writePassword();
            client->read(self);

            // Add the client to the list
            {
                std::unique_lock lock(mutex); // Lock the readers to prevent of using the sockets when adding another one
                clientList.push_back(std::move(client));
            }
        }
        // Retry if there is other clients
        accept();
    });
}
#pragma endregion

#pragma region COMMANDS
#pragma region LOAD
std::unique_ptr<IPacket> CommandServer::loadVideo(Serializer& s)
{
    // Make the abstract packet and set it to the wanted packet
    std::unique_ptr<IPacket> packet = std::make_unique<PacketLoad>();
    PacketLoad* p = dynamic_cast<PacketLoad*>(packet.get());

    // Add the type of the packet
    p->type = COMMAND_TYPE::LOAD;
    p->timePoint = s.read<double>();

    // Read the string buffer
    p->name = s.readString();
    p->path = s.readString();
    p->frameFormat = s.readString();
    p->audioFormat = s.readString();
    p->videoFormat = s.readString();

    // Read the numerical data
    p->width = s.read<uint16_t>();
    p->height = s.read<uint16_t>();
    p->fps = s.read<uint8_t>();

    // Read the audio data
    p->audioSampleRate = s.read<uint32_t>();
    p->audioChannels = s.read<uint16_t>();
    p->audioQuality = s.read<int8_t>();

    // Return the packet
    return std::move(packet);
}
#pragma endregion

#pragma region CLOSE
std::unique_ptr<IPacket> CommandServer::closeVideo(Serializer& s)
{
    // Make the abstract packet and set it to the wanted packet
    std::unique_ptr<IPacket> packet = std::make_unique<PacketClose>();
    PacketClose* p = dynamic_cast<PacketClose*>(packet.get());

    // Add the type of the packet
    p->type = COMMAND_TYPE::CLOSE;
    p->timePoint = s.read<double>();

    // Read the string buffer
    p->name = s.readString();

    // Return the packet
    return std::move(packet);
}
#pragma endregion

std::unique_ptr<IPacket> CommandServer::receivePacket(const byte_stream& stream)
{
    // Deserialize the first argument "TYPE" to determine with what type of packet we want to get
    Serializer s{ stream };
    COMMAND_TYPE type = s.read<COMMAND_TYPE>();

    // Return the packet
    return callMap[type](s);
}
#pragma endregion

#pragma region OBSERVER
void CommandServer::attach(IObserver* obs)
{
    obsList.push_back(obs);
}

void CommandServer::notify(IPacket* packet)
{
    for (auto& obs: obsList)
    {
        obs->call(packet);
    }
}
#pragma endregion

#pragma region UPDATE
void CommandServer::update()
{
    // Remove the clients when they are deconnected
    {
        std::unique_lock lock(mutex);
        for (auto client = clientList.begin(); client != clientList.end();)
        {
            // Add the client id to the set
			if (!clientIndexSet->contains((*client)->id))
                clientIndexSet->insert((*client)->id);

            if ((*client)->toRemove)
            {
                clientIndexSet->erase((*client)->id); // Remove the client id from the set
				client = clientList.erase(client); // Remove the client from the list
                continue;
            }
            (*client)->update();
            client++;
        }
    }

	// Send the packet to the observers
    {
        std::lock_guard<std::mutex> lock(packetMutex);
        while (!packetQueue.empty())
        {
            notify(packetQueue.front().get());
            packetQueue.pop();
        }
    }
}
#pragma endregion


