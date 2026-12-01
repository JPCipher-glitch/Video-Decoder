#ifndef SERVER_CLIENT_HPP
#define SERVER_CLIENT_HPP

#include "asio_utils.hpp"
#include <array>
#include <thread>

class CommandServer;
struct ClientStuff : public std::enable_shared_from_this<ClientStuff>
{
	bool authenticated = false;

	TcpSocket socket;
	std::array<uint8_t, 1024> buffer;
	std::atomic_bool toRemove{ false };
	std::string challengeBuffer;

	ClientStuff(TcpSocket&& socket);
	~ClientStuff();
	std::string generateChallenge();
	void read(std::weak_ptr<CommandServer> command);
	void writePassword();
};
#endif
