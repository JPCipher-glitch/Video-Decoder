#ifndef VIDEO_PACKET_CLOSE_HPP
#define VIDEO_PACKET_CLOSE_HPP

#include "video/packets/video_packets.hpp"

struct PacketClose : public IPacket
{
	~PacketClose() override {};
};

#endif