#ifndef SERVER_COMMAND_HPP
#define SERVER_COMMAND_HPP

#include "server/asio_utils.hpp"
#include "server/server_client.hpp"

#include "serializer/command_type.hpp"
#include "observer.hpp"

#include <shared_mutex>
#include <vector>
#include <queue>

using byte = uint8_t;
using byte_stream = std::vector<uint8_t>;

class Serializer;
class ErrorHandler;
class IndexSetContainer;
class CommandServer : public std::enable_shared_from_this<CommandServer>
{
private:
	IoContext& ctx;
	TcpSocket mainSocket;
	Acceptor acceptor;

	std::vector<IObserver*> obsList;
	std::unordered_map<COMMAND_TYPE, std::function<std::unique_ptr<IPacket>(Serializer&)>> callMap;
	std::vector<std::shared_ptr<ClientStuff>>& clientList;
	std::shared_ptr<IndexSetContainer> clientIndexSet;

	std::shared_mutex mutex;
	std::atomic_bool running = true;
public:
	CommandServer(ErrorHandler& errorHandler, IoContext& ctx, std::vector<std::shared_ptr<ClientStuff>>& clientList, std::shared_ptr<IndexSetContainer> clientIndexSet);
	~CommandServer();

	ErrorHandler& errorHandler;
	std::queue<std::unique_ptr<IPacket>> packetQueue;
	std::mutex packetMutex;

	bool isRunning() { return running; };

	std::unique_ptr<IPacket> loadVideo(Serializer& s);
	std::unique_ptr<IPacket> closeVideo(Serializer& s);
	std::unique_ptr<IPacket> receivePacket(const byte_stream& stream);

	void attach(IObserver* obs);
	void notify(IPacket* packet);

	void accept();
	void update();
};

#endif
