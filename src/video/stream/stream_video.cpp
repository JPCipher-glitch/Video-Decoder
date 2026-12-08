#include "video/stream/stream_video.hpp"

#include <iostream>
#include <iomanip>
#include <sstream>

namespace fs = std::filesystem;

#pragma region CONSTRUCTOR
StreamVideo::StreamVideo(StreamFrameSettings s, ErrorHandler& errorHandler, VideoLifetime& videoLifetime, LoadingHandler& loadingHandler) : settings{ s }, IVidStream{ errorHandler, videoLifetime, loadingHandler, s.path, s.stream, s.streamIndex }
{
    loadingWeight = 0.3;
	preloadingFrameLimit = 120; // Preload 120 frames by default

    createFramesCache();
    loadDecoder();
    loadEncoder();
    loadFrame();
    loadFilter();
    loadSwsContext();
    createExportFrame();
}
#pragma endregion

#pragma region DESTRUCTOR
StreamVideo::~StreamVideo()
{
    // Cleanup
    av_frame_free(&frame);
    av_frame_free(&filteredFrame);
    av_packet_free(&sendPacket);
    av_packet_free(&receivePacket);
    avcodec_free_context(&decoderContext);
    avcodec_free_context(&encoderContext);
	// Filter cleanup
    if (filterData.filterGraph != nullptr)
    {
        avfilter_graph_free(&filterData.filterGraph);
        filterData.bufferSrcContext = nullptr;
        filterData.bufferSinkContext = nullptr;
    }
}
#pragma endregion

#pragma region DECODER
void StreamVideo::loadDecoder()
{
    if (invalid) return;

    // Find a registered decoder
    if (stream->codecpar->codec_id == AV_CODEC_ID_AV1)
		decoder = avcodec_find_decoder_by_name("libdav1d"); // Use libdav1d decoder for AV1 files
    else
        decoder = avcodec_find_decoder(stream->codecpar->codec_id);

    // Create decoder context
    decoderContext = avcodec_alloc_context3(decoder);
    avcodec_parameters_to_context(decoderContext, stream->codecpar); // Copy codec parameters into codec context
    decoderContext->pkt_timebase = stream->time_base;

    // Open decoder
    int result = avcodec_open2(decoderContext, decoder, nullptr);
    if (result < 0)
    {
        char errorBuffer[AV_ERROR_MAX_STRING_SIZE];
        av_strerror(result, errorBuffer, sizeof(errorBuffer));

        std::cerr << "Decoder initialization failed: " << errorBuffer << std::endl;

        invalid = true;
        errorHandler.showError(std::format("Cannot open video-stream decoder:\n{}", errorBuffer), false);
        return;
    }
}
#pragma endregion

#pragma region ENCODER
void StreamVideo::loadEncoder()
{
    if (invalid) return;

    // Find the encoder context
    encoder = avcodec_find_encoder(AVCodecID::AV_CODEC_ID_PNG);

    // Create the PNG encoder
    encoderContext = avcodec_alloc_context3(encoder);

    // Calculate the FPS
    double fps = av_q2d(stream->avg_frame_rate);
	uint8_t roundedFps = static_cast<uint8_t>(std::round(fps));
    uint8_t finalFps = std::min(roundedFps, settings.fps); // Use the minimum between the rounded FPS and the user-defined FPS
    settings.fps = std::max(finalFps, uint8_t(1U));

    // Get the settings
    encoderContext->width = settings.width;
    encoderContext->height = settings.height;
    encoderContext->pix_fmt = AV_PIX_FMT_RGB24;
    encoderContext->time_base = { 1, settings.fps };
	// Frame multithreading settings
	encoderContext->thread_count = 0; // Use automatic thread count for the encoder
	encoderContext->thread_type = FF_THREAD_FRAME; // Use frame-level multithreading for the encoder
    encoderContext->compression_level = 1; // Configure PNG compression

    // Open encoder
    avcodec_open2(encoderContext, encoder, nullptr);
}
#pragma endregion

#pragma region FILTER
bool StreamVideo::loadFilter()
{
    if (invalid) return false;

	const AVFilter* bufferSrc = avfilter_get_by_name("buffer"); // Get the filter where the frame will be sent to
	const AVFilter* bufferSink = avfilter_get_by_name("buffersink"); // Get the filter where the frame will be received from

	// Create the filter graph
    filterData.filterGraph = avfilter_graph_alloc();
    if (filterData.filterGraph == nullptr)
        return false;

    const AVRational timeBase = stream->time_base;
    const AVRational sampleAspectRatio = decoderContext->sample_aspect_ratio;

	// Define the arguments for the buffer source filter
    char args[512];
    snprintf(args, sizeof(args), "video_size=%dx%d:pix_fmt=%d:time_base=%d/%d:pixel_aspect=%d/%d", decoderContext->width, decoderContext->height, decoderContext->pix_fmt, timeBase.num, timeBase.den, sampleAspectRatio.num, sampleAspectRatio.den);

	// Create the instances of the buffer source and buffer sink filters
    avfilter_graph_create_filter(&filterData.bufferSrcContext, bufferSrc, "in", args, nullptr, filterData.filterGraph);
    avfilter_graph_create_filter(&filterData.bufferSinkContext, bufferSink, "out", nullptr, nullptr, filterData.filterGraph);

	// Create the FPS filter to limit the frame rate
    AVFilterContext* fpsFilter = nullptr;
    std::string fpsArgs = std::format("fps={}", settings.fps);
    avfilter_graph_create_filter(&fpsFilter, avfilter_get_by_name("fps"), "fps", fpsArgs.c_str(), nullptr, filterData.filterGraph);

	// Link the filters together
    avfilter_link(filterData.bufferSrcContext, 0, fpsFilter, 0);
    avfilter_link(fpsFilter, 0, filterData.bufferSinkContext, 0);

	// Configure the filter graph
    if (avfilter_graph_config(filterData.filterGraph, nullptr) < 0)
    {
        invalid = true;
        errorHandler.showError("Cannot configure the filter graph", false);
        return false;
    }

	std::cout << std::format("FPS: {}", settings.fps) << std::endl;

    return true;
}
#pragma endregion


#pragma region SWS CONTEXT
void StreamVideo::loadSwsContext()
{
    if (invalid) return;

    // Create the context to convert the frame into a RGB frame
    swsContext = sws_getContext
    (
        decoderContext->width,
        decoderContext->height,
        decoderContext->pix_fmt,

        encoderContext->width,
        encoderContext->height,
        AV_PIX_FMT_RGB24,

        SWS_POINT,
        nullptr,
        nullptr,
        nullptr
    );
}
#pragma endregion

#pragma region EXPORT FRAME
void StreamVideo::createExportFrame()
{
    if (invalid) return;

    // Create the RGB frame
    exportFrame = av_frame_alloc();

    exportFrame->format = AV_PIX_FMT_RGB24;
    exportFrame->width = encoderContext->width;
    exportFrame->height = encoderContext->height;

	// Return an error when the size is null or negative
    if (settings.width <= 0 || settings.height <= 0)
    {
        invalid = true;
        errorHandler.showError(std::format("The frame resolution is null, you have to set a resolution larger than: {}x{}", settings.width, settings.height), false);
        return;
    }
    else if(settings.width > widthLimit || settings.height > heightLimit)
    {
        invalid = true;
        errorHandler.showError(std::format("The frame resolution is too large,\nplease set a resolution smaller than or equal to: {}x{}", widthLimit, heightLimit), false);
        return;
    }

    if (av_frame_get_buffer(exportFrame, 0) < 0)
    {
        invalid = true;
        errorHandler.showError("Cannot allocate export frame buffer", false);
        return;
    }
}
#pragma endregion


#pragma region CACHE
void StreamVideo::createFramesCache()
{
    // Create the video's cache directory if it don't yet exist
    fs::path audioDirectory = std::format("{}/frames", path);
    if (!fs::exists(audioDirectory))
        fs::create_directories(audioDirectory);
}
#pragma endregion


#pragma region FILE PATH
fs::path StreamVideo::getFilePath(int64_t index, const std::string& format)
{
    fs::path filePath = std::format("{}/frames/frame_{:06}{}", path, index, format);
    return filePath;
}
#pragma endregion

#pragma region LOADING
void StreamVideo::addProgress()
{
    // Calculate the progress wait
    double totalWeight = loadingWeight / loadingHandler.loadingWeightRatio * 100.0;
    double weight = totalWeight / static_cast<double>(preloadingFrameLimit);
    loadingHandler.addProgress(weight);
}
#pragma endregion

#pragma region FRAME
void StreamVideo::loadFrame()
{
    if (invalid) return;
    // Allocate the AVPacket & AVFrame
    sendPacket = av_packet_alloc();
    frame = av_frame_alloc();
    receivePacket = av_packet_alloc();
    filteredFrame = av_frame_alloc();
}

bool StreamVideo::writeFrame(AVFormatContext*& formatContext)
{
    if (invalid) return false;

    // Get the audio stream
    if (sendPacket->stream_index == streamIndex)
    {
        // Send compressed packet to decoder
        int result = avcodec_send_packet(decoderContext, sendPacket);
        if (result < 0)
        {
            invalid = true;

            char errorBuffer[AV_ERROR_MAX_STRING_SIZE];
            av_strerror(result, errorBuffer, sizeof(errorBuffer));

            errorHandler.showError(std::format("Video Stream - Decoder error: {}", errorBuffer), false);
            std::cerr << "Video Stream - Decoder error: " << errorBuffer << std::endl;
            return false;
        }

        // Receive decoded frames
        while (!videoLifetime.isDone)
        {
            // Receive the decoded data frame
            int result = avcodec_receive_frame(decoderContext, frame);
            if (result == AVERROR(EAGAIN) || result == AVERROR_EOF)
                return true;

            // Convert the PTS into a timestamp estimation calculated with FFMPEG
            if (frame->pts == AV_NOPTS_VALUE && frame->best_effort_timestamp != AV_NOPTS_VALUE)
                frame->pts = frame->best_effort_timestamp;

			// Send the frame to the filter graph
            result = av_buffersrc_add_frame_flags(filterData.bufferSrcContext, frame, AV_BUFFERSRC_FLAG_KEEP_REF);
            if (result == AVERROR(EAGAIN) || result == AVERROR_EOF)
                return true;

			// Check if the frame has been sent to the filter graph
            if (result < 0)
            {
                invalid = true;
                errorHandler.showError("Cannot send frame to filter graph in Video Stream", false);
                return false;
            }

			// Get the filtered frame from the filter graph
            while (av_buffersink_get_frame(filterData.bufferSinkContext, filteredFrame) >= 0)
            {
                // Create the audio file
                saveAsFile();
                // Add loading progress
                addProgress();

                // Wipe the packet to reusing it
                av_frame_unref(filteredFrame);
            }

            // Wipe the packet to reusing it
            av_frame_unref(frame);
        }
    }
    av_packet_unref(sendPacket); // Wipe the packet to reusing it
    return true;
}

void StreamVideo::receiveFrame(AVFormatContext*& formatContext)
{
    if (invalid) return;

    loadingHandler.setStatus("Loading Frames");
    loadingStart = std::chrono::duration<float>(std::chrono::steady_clock::now().time_since_epoch()).count();

    av_seek_frame(formatContext, streamIndex, 0, AVSEEK_FLAG_BACKWARD); // Reset the reader cursor into the start
    avcodec_flush_buffers(decoderContext); // Wipe the last buffers before reading another sample

    // Decode frames
    while (av_read_frame(formatContext, sendPacket) >= 0 && !videoLifetime.isDone && !invalid)
    {
        if (!writeFrame(formatContext) || frameIndex >= preloadingFrameLimit)
            break;
    }

	// Flush the decoder
    avcodec_send_packet(decoderContext, nullptr);
    while (avcodec_receive_frame(decoderContext, frame) >= 0)
    {
        av_buffersrc_add_frame_flags(filterData.bufferSrcContext, frame, AV_BUFFERSRC_FLAG_KEEP_REF);
        av_frame_unref(frame);
    }

	// Flush the filter decoder
    av_buffersrc_add_frame_flags(filterData.bufferSrcContext, nullptr, 0);
	// Get the lost frames from the filter graph
    while (av_buffersink_get_frame(filterData.bufferSinkContext, filteredFrame) >= 0)
    {
        // Create the audio file
        saveAsFile();
        // Add loading progress
        addProgress();

        // Wipe the packet to reusing it
        av_frame_unref(filteredFrame);
    }

    // Flush the encoder
    int result = avcodec_send_frame(encoderContext, nullptr);
    if (result == AVERROR(EAGAIN))
    {
        savePacket();
        result = avcodec_send_frame(encoderContext, nullptr);
    }
    if (result < 0 && result != AVERROR_EOF)
    {
        invalid = true;
        errorHandler.showError("Cannot flush video encoder", false);
        return;
    }
	// Get the lost frames from the encoder
    while ((result = avcodec_receive_packet(encoderContext, receivePacket)) >= 0)
    {
		exportFile(); // Export the frame into a file
    }

    double now = std::chrono::duration<float>(std::chrono::steady_clock::now().time_since_epoch()).count();
    double duration = (now - loadingStart);

    std::cout << std::format("Frame loading duration: {}s\n", duration);
}
#pragma endregion

#pragma region FILE
void StreamVideo::saveAsFile()
{
    // Rescale the export filteredFrame with the sws ctx
    exportFrame->pts = frameIndex++;
    sws_scale
    (
        swsContext,

        filteredFrame->data,
        filteredFrame->linesize,

        0,
        filteredFrame->height,

        exportFrame->data,
        exportFrame->linesize
    );

    // Create the frame packet
    while (!videoLifetime.isDone)
    {
        int result = avcodec_send_frame(encoderContext, exportFrame);
        if (result == AVERROR(EAGAIN))
        {
            // The encoder still has packets waiting to be received
            if (!savePacket())
                return;

            // The frame was NOT accepted and retry the same frame
            continue;
        }

        if (result < 0)
        {
            std::cerr << "PNG encoding error!" << std::endl;
            return;
        }

        break;
    }

    // Retrieve all packets currently available
    if (!videoLifetime.isDone)
        savePacket();
}

bool StreamVideo::savePacket()
{
    while (!videoLifetime.isDone)
    {
        // Receive the exported packet 
        int result = avcodec_receive_packet(encoderContext, receivePacket);
        if (result == AVERROR(EAGAIN) || result == AVERROR_EOF)
        {
            av_packet_unref(receivePacket);
            return true;
        }

        // Stop the process when the packet import was failed
        if (result < 0)
        {
            std::cerr << "PNG encoding error!" << std::endl;
            av_packet_unref(receivePacket);
            return false;
        }

		// Export the packet into a file
        bool exportSuccess = exportFile();
		if (!exportSuccess) // Stop the process when the packet export was failed
            return false;
    }
    return false;
}
#pragma endregion
#pragma region EXPORT FILE
bool StreamVideo::exportFile()
{
    // Get the frame index of the packet
    int64_t index = receivePacket->pts;
    if (index == AV_NOPTS_VALUE) // Don't write the file with an invalid PTS
    {
        std::cerr << "PNG packet has no PTS!" << std::endl;
        av_packet_unref(receivePacket);
        return false;
    }
    // Save the encoded packet
    file.open(getFilePath(index, settings.format), std::ios::binary);
    file.write(reinterpret_cast<const char*>(receivePacket->data), receivePacket->size);

    // Close the frame file
    bool success = file.good();
    file.close();
    // Wipe the packet when finishing to use
    av_packet_unref(receivePacket);

	return success;
}
#pragma endregion
#pragma region CLOSE FILE
void StreamVideo::closeFile()
{
    file.close();
}
#pragma endregion
#pragma endregion