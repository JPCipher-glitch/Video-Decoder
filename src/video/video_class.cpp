#include "video/video_class.hpp"
#include "lifetime.hpp"

#include "video/stream/stream_audio.hpp"
#include "video/stream/stream_subtitles.hpp"
#include "video/stream/stream_video.hpp"

#include <iostream>
#include <filesystem>
#include <format>

namespace fs = std::filesystem;

#pragma region ASSETS
void VideoClass::loadAssets()
{
	// Don't load the assets if the video is already loading
	if (loading.exchange(true))
		return;

	loading = true; // Set the loading state to true
	streamTimeStart = std::chrono::duration<float>(std::chrono::steady_clock::now().time_since_epoch()).count();

	loadingTask = std::jthread([this](std::stop_token stopToken)
	{
		for (auto& video : stuff.videoStreamMap)
		{
			std::lock_guard<std::mutex> lock(mutex);
			// Stop the loading if requested
			if (stopToken.stop_requested())
			{
				video.second->closeFile(); // Close the file if it was opened
				return;
			}

			video.second->receiveFrame(stuff.formatContext); // Receive all the frames from the video stream
		}

		if (loadingHandler->isCancelled())
			loaded = false;
		else
			loaded = true;
		
		loading = false;
	});
}

void VideoClass::releaseAssets()
{
	loaded = false;
	// Remove the cache directory
	fs::path dirPath = std::format("{}/.cache/{}", path, settings.name);
	if (fs::exists(dirPath) && fs::is_directory(dirPath))
		fs::remove_all(dirPath);
}
#pragma endregion

#pragma region STREAMS
void VideoClass::loadContext()
{
	if (!valid) return;
	// Open video
	if (avformat_open_input(&stuff.formatContext, std::format("{}{}", settings.path, settings.videoFormat).c_str(), nullptr, nullptr) < 0)
	{
		valid = false;
		errorHandler.showError(std::format("The following video was not found in this path:\n\"{}{}\"", settings.path, settings.videoFormat), false);
		std::cerr << std::format("ERROR: Invalid video path: {}{}\n", settings.path, settings.videoFormat);
	}
}

void VideoClass::loadStreams()
{
	if (!valid) return;
	if (!stuff.formatContext) return;

	// Read stream information
	avformat_find_stream_info(stuff.formatContext, nullptr);

	// Find video stream
	for (int i = 0; i < stuff.formatContext->nb_streams; i++)
	{
		AVMediaType type = stuff.formatContext->streams[i]->codecpar->codec_type;
		if (stuff.availableStreamType.contains(type) && loadStreamMap.contains(type)) // Add each available stream necessary to extract data into the video file
		{
			// Create the stream
			AVStream* s = stuff.formatContext->streams[i];
			std::unique_ptr<IVidStream> stream = loadStreamMap[type](s, i);

			// Add the stream weight into the global ratio
			loadingHandler->loadingWeightRatio += stream->getLoadingWeight();

			// Insert the stream in the map
			std::lock_guard<std::mutex> lock(mutex);
			stuff.videoStreamMap.insert(std::make_pair(type, std::move(stream)));
		}
	}
}
#pragma endregion

#pragma region VALID
bool VideoClass::isValid()
{
	return valid;
}
#pragma endregion

#pragma region CLOSE
void VideoClass::close()
{
	if (valid)
	{
		std::cout << std::format("VIDEO CLOSED: {} -> {}{}\n", settings.name, settings.path, settings.videoFormat);

		if (loading)
			cancelLoading(); // Cancel the loading if it is still loading
		else
			valid = false;
	}
}
#pragma endregion


#pragma region INFOS
void VideoClass::displayInfo()
{
	
}
#pragma endregion


#pragma region CACHE
void VideoClass::createCacheFolder()
{
	if (!valid) return;

	// Create the video's cache directory if it don't yet exist
	fs::path videoDirectory = std::format("{}/.cache/{}", path, settings.name);
	if (!fs::exists(videoDirectory))
	{
		try
		{
			fs::create_directories(videoDirectory);
		}
		catch (const std::filesystem::filesystem_error& e)
		{
			valid = false;
			errorHandler.showError(std::format("Failed to create the cache directory \"{}\"", videoDirectory.string()), false);
		}
	}
}
#pragma endregion

#pragma region TASK LIFETIME
void VideoClass::requestStop()
{
	// Stop the loading task if it's still running
	loadingTask.request_stop();
	videoLifetime.isDone = true;
}

void VideoClass::join()
{
	// Wait for the loading task to finish
	if (loadingTask.joinable())
		loadingTask.join();
}
#pragma endregion


#pragma region CONSTRUCTOR
VideoClass::VideoClass(const std::string& path, PacketLoad* packet, ErrorHandler& handler) : path{ path }, settings{ *packet }, errorHandler{ handler }
{
	// Create the loading handler
	loadingHandler = new LoadingHandler(packet->name);

	// Fill the load map
	loadStreamMap.emplace(AVMediaType::AVMEDIA_TYPE_VIDEO, [this](AVStream* stream, int streamIndex)
	{
		StreamFrameSettings frameSettings{ std::format("{}/.cache/{}", this->path, settings.name), settings.frameFormat, stream, streamIndex, settings.width, settings.height, settings.fps };
		auto s = std::make_unique<StreamVideo>(frameSettings, errorHandler, videoLifetime, *loadingHandler);
		return std::move(s);
	});
	loadStreamMap.emplace(AVMediaType::AVMEDIA_TYPE_AUDIO, [this](AVStream* stream, int streamIndex) 
	{
		StreamAudioSettings audioSettings{ std::format("{}/.cache/{}", this->path, settings.name), settings.audioFormat, stream, streamIndex, settings.audioSampleRate, settings.audioChannels, settings.audioQuality };
		auto s = std::make_unique<StreamAudio>(audioSettings, errorHandler, videoLifetime, *loadingHandler);
		return std::move(s);
	});
	loadStreamMap.emplace(AVMediaType::AVMEDIA_TYPE_SUBTITLE, [this](AVStream* stream, int streamIndex)
	{
		StreamSubSettings subSettings{ std::format("{}/.cache/{}", this->path, settings.name), stream, streamIndex };
		auto s = std::make_unique<StreamSubtitles>(subSettings, errorHandler, videoLifetime, *loadingHandler);
		return std::move(s);
	});

	// Display the time to receive the packet
	if (valid)
	{
		double now = std::chrono::duration<float>(std::chrono::steady_clock::now().time_since_epoch()).count();
		double duration = now - settings.timePoint;
		std::cout << std::format("VIDEO LOADED: {} -> {}{} in {}s\n", settings.name, settings.path, settings.videoFormat, duration);
	}
}
#pragma endregion

#pragma region DESTRUCTOR
VideoClass::~VideoClass()
{
	// Cancel loading
	if (loadingHandler)
		loadingHandler->cancelLoading();

	// Close the video context
	avformat_close_input(&stuff.formatContext);
}
#pragma endregion

#pragma region LOAD
void VideoClass::load()
{
	if (!valid)
		return;

	createCacheFolder();
	loadContext();
	loadStreams();
	loadAssets();
}
#pragma endregion

#pragma region CANCEL LOADING
void VideoClass::cancelLoading()
{
	if (loadingHandler)
		loadingHandler->cancelLoading();
}
#pragma endregion


#pragma region UPDATE
void VideoClass::update()
{
	// Initialize the streams
	if (!initialized)
		load();

	initialized = true;

	// Update the loading handler
	if (loadingHandler)
	{
		loadingHandler->update();
		// Close the video cache if the loading was cancelled
		if (loadingHandler->isCancelled())
		{
			valid = false;
			std::cout << std::format("CANCELLED LOADING : {} -> {}{}\n", settings.name, settings.path, settings.videoFormat);
			requestStop();
			join();
			return;
		}
	}

	if (!loaded) return; // Don't execute the rest of the class programm while it is not yet loaded

	loadingHandler->addProgress(1.0); // Complete the loading progress when the loading is finished (It generally stop nearly 99%)

	// LOG
	if (!islog)
	{
		double now = std::chrono::duration<float>(std::chrono::steady_clock::now().time_since_epoch()).count();
		double duration = now - streamTimeStart;

		std::cout << std::format("STREAMS LOADED in {}s\n", duration);
		islog = true;
	}

	// Erase all the invalid streams that got an error
	{
		std::lock_guard<std::mutex> lock(mutex);
		for (auto video = stuff.videoStreamMap.begin(); video != stuff.videoStreamMap.end();)
		{
			if (video->second->isInvalid())
				video = stuff.videoStreamMap.erase(video);
			else
				video++;
		}
	}
	
}
#pragma endregion