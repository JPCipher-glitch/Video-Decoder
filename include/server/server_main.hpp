#ifndef SERVER_MAIN_HPP
#define SERVER_MAIN_HPP

#include "server/asio_utils.hpp"
#include "server/server_command.hpp"
#include "server/server_heartbeat.hpp"

#include <thread>
#include <vector>

using byte = uint8_t;
using byte_stream = std::vector<uint8_t>;

class ClientStuff;
class ErrorHandler;
class IObserver;
class MainServer
{
private:
	IoContext ctx;
	std::shared_ptr<CommandServer> commandServer;
	std::shared_ptr<HeartbeatServer> heartbeatServer;

	ErrorHandler& errorHandler;
	std::vector<std::shared_ptr<ClientStuff>> clientList;
	std::jthread task;
public:
	MainServer(ErrorHandler& errorHandler, std::vector<IObserver*> obsList);
	~MainServer();

	void update();
	void run();
};

#endif
