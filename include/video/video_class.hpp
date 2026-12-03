#ifndef VIDEO_CLASS_HPP
#define VIDEO_CLASS_HPP

#include "video/video_stuff.hpp"
#include "video/packets/video_packets.hpp"
#include "video/packets/video_packet_load.hpp"
#include "video/video_lifetime.hpp"
#include "video/loading/loading_handler.hpp"
#include "error_handler.hpp"

#include <atomic>
#include <thread>
#include <mutex>
#include <functional>
#include <unordered_map>
#include <string>

class LoadingHandler;

class VideoClass final
{
private:
	std::mutex mutex;

	std::jthread loadingTask;
	std::atomic<bool> loaded = false;
	std::atomic<bool> loading = false;

	std::string path;
	PacketLoad settings;
	VideoStuff stuff;
	VideoLifetime videoLifetime;
	ErrorHandler& errorHandler;
	
	LoadingHandler* loadingHandler{ nullptr };

	double streamTimeStart = 0.0;

	bool islog = false;
	bool initialized = false;
	bool valid = true;

	std::unordered_map<AVMediaType, std::function<std::unique_ptr<IVidStream>(AVStream*, int)>> loadStreamMap;

	void createCacheFolder();

	void loadContext();
	void loadStreams();
	void displayInfo();
public:
	VideoClass(const std::string& path, PacketLoad* packet, ErrorHandler& errorHandler);
	~VideoClass();

	bool isLoading() { return loading; };
	bool isLoaded() { return loaded; };

	void loadAssets();
	void releaseAssets();

	bool isValid();
	void requestStop();
	void join();
	void cancelLoading();

	void load();
	void close();
	void update();
};

#endif
