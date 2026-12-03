#ifndef SERVER_DEBUG_HPP
#define SERVER_DEBUG_HPP

#include "asio_utils.hpp"

#include <functional>
#include <thread>
#include <mutex>
#include <unordered_map>
#include <sstream>

class Lifetime;
class Serializer;
class ErrorHandler;
class IPacket;

class DebugClient : public std::enable_shared_from_this<DebugClient>
{
private:
	IoContext ctx;
	TcpSocket socket;
	Resolver resolver;

	Lifetime& lifetime;
	ErrorHandler& errorHandler;

	std::string command;
	std::array<uint8_t, 1024> buffer;

	void read();
	void writePassword(const std::string& challenge);
	void displayBanner();
	void loadVideo(Serializer& s, std::stringstream& stream);
	void closeVideo(Serializer& s, std::stringstream& stream);
	void sendPacket(const std::string& name, std::stringstream& stream);

	std::unordered_map<std::string, std::function<void(Serializer&, std::stringstream&)>> callMap;
	std::unordered_map<std::string, std::function<void(std::stringstream&, IPacket*)>> commandMap;

	std::mutex mutex;
	std::mutex readingMutex;
	std::jthread contextTask;
	std::jthread task;
	std::atomic_bool running = true;

	void handlerTask(std::stop_token stopToken);
public:
	DebugClient(Lifetime& lifetime, ErrorHandler& errorHandler);
	~DebugClient();

	void run();
};

#endif