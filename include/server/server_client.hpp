#ifndef SERVER_CLIENT_HPP
#define SERVER_CLIENT_HPP

#include "asio_utils.hpp"
#include "timer.hpp"
#include <array>
#include <thread>

class CommandServer;
struct ClientStuff : public std::enable_shared_from_this<ClientStuff>
{
	uint64_t id{ 0 };
	bool authenticated = false;

	IoContext& ctx;

	TcpSocket commandSocket;
	UdpSocket heartbeatSocket;
	UdpEndpoint heartbeatEndpoint;

	Timer timer;
	float globalTime{ 0.f };
	float sendingDelay{ 0.1f };

	std::array<uint8_t, 1024> buffer;
	std::atomic_bool toRemove{ false };
	std::string challengeBuffer;

	ClientStuff(IoContext& ctx, TcpSocket&& commandSocket);
	~ClientStuff();
	std::string generateChallenge();
	void read(std::weak_ptr<CommandServer> command);
	void writePassword();
	void refresh();
	void update();
};
#endif
