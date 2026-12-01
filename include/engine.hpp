#ifndef ENGINE_HPP
#define ENGINE_HPP

#include "video/video_manager.hpp"
#include "server/server_main.hpp"
#include "server/server_debug.hpp"
#include "lifetime.hpp"
#include "error_handler.hpp"

#include <filesystem>

class Engine
{
private:
	std::string path;

	VideoManager videoManager;
	MainServer mainServer;
	Lifetime lifetime;
	std::shared_ptr<DebugClient> debug;
	ErrorHandler errorHandler;

	void createCache(const std::string& path);
	bool setDirectoryHidden(const std::filesystem::path& path);
public:
	Engine(const std::string& path);
	~Engine();

	void run();
};

#endif
