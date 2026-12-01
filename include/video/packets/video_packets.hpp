#ifndef VIDEO_PACKETS_HPP
#define VIDEO_PACKETS_HPP

#include "serializer/command_type.hpp"
#include <string>

struct IPacket
{
	std::string name;
	COMMAND_TYPE type;
	double timePoint = 0;
	virtual ~IPacket() {};
};

#endif
