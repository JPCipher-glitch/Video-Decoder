#ifndef SERVER_HEARTBEAT_HPP
#define SERVER_HEARTBEAT_HPP

#include "server/asio_utils.hpp"
#include "server/server_client.hpp"

#include "serializer/command_type.hpp"
#include "observer.hpp"
#include "timer.hpp"

#include <shared_mutex>
#include <vector>
#include <queue>

using byte = uint8_t;
using byte_stream = std::vector<uint8_t>;

class Serializer;
class ErrorHandler;
class Lifetime;
class IndexSetContainer;
class HeartbeatServer : public std::enable_shared_from_this<HeartbeatServer>
{
private:
	IoContext& ctx;
	UdpSocket mainSocket;
	UdpEndpoint endpoint;

	Timer timer;
	Lifetime& lifetime;

	std::array<char, 1024> buffer;
	std::vector<std::shared_ptr<ClientStuff>>& clientList;
	std::shared_ptr<IndexSetContainer> clientIndexSet;
	std::atomic_bool running = true;
	std::mutex mutex;

	float globalTime{ 0.f };
	float expirationTime{ 10.f };
public:
	HeartbeatServer(ErrorHandler& errorHandler, Lifetime& lifetime, IoContext& ctx, std::shared_ptr<IndexSetContainer> clientIndexSet);
	~HeartbeatServer();
	
	ErrorHandler& errorHandler;

	bool isRunning() { return running; };
	void read();
	void refresh();
	void update();
};

#endif
