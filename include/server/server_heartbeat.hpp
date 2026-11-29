#ifndef SERVER_HEARTBEAT_HPP
#define SERVER_HEARTBEAT_HPP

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
class HeartbeatServer : public std::enable_shared_from_this<HeartbeatServer>
{
private:
	IoContext& ctx;
	UdpSocket mainSocket;
	UdpEndpoint endpoint;

	std::vector<std::shared_ptr<ClientStuff>>& clientList;
	std::atomic_bool running = true;
public:
	HeartbeatServer(ErrorHandler& errorHandler, IoContext& ctx, std::vector<std::shared_ptr<ClientStuff>>& clientList);
	~HeartbeatServer();

	ErrorHandler& errorHandler;

	bool isRunning() { return running; };
	void update();
};

#endif
