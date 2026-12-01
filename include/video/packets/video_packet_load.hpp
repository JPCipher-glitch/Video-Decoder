#ifndef VIDEO_PACKET_LOAD_HPP
#define VIDEO_PACKET_LOAD_HPP

#include "video/packets/video_packets.hpp"

struct PacketLoad : public IPacket
{
	std::string path;

	// File formats
	std::string frameFormat = ".jpg";
	std::string audioFormat = ".wav";
	std::string videoFormat = ".mp4";

	// Video settings
	uint16_t width = 1920U;
	uint16_t height = 1080U;
	uint8_t fps = 60U;

	// Audio settings
	uint32_t audioSampleRate = 44100U;
	uint16_t audioChannels = 2U;
	int8_t audioQuality = 6U; // Apply only for .ogg audio

	~PacketLoad() override {};
};

#endif