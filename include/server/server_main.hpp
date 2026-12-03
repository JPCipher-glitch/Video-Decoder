#ifndef SERVER_MAIN_HPP
#define SERVER_MAIN_HPP

#include "server/asio_utils.hpp"
#include "server/server_command.hpp"
#include "server/server_heartbeat.hpp"
#include "server/index_set_container.hpp"

#include <thread>

using byte = uint8_t;
using byte_stream = std::vector<uint8_t>;

class ClientStuff;
class ErrorHandler;
class IObserver;
class Lifetime;
class MainServer
{
private:
	IoContext ctx;
	std::shared_ptr<CommandServer> commandServer;
	std::shared_ptr<HeartbeatServer> heartbeatServer;

	ErrorHandler& errorHandler;
	std::shared_ptr<IndexSetContainer> indexSetContainer;
	std::vector<std::shared_ptr<ClientStuff>> clientList;
	
	std::jthread task;
public:
	MainServer(ErrorHandler& errorHandler, Lifetime& lifetime, std::vector<IObserver*> obsList);
	~MainServer();

	void update();
	void run();
};

#endif
