#ifndef COMMAND_TYPE_HPP
#define COMMAND_TYPE_HPP

#include <stdint.h>

enum class COMMAND_TYPE : uint8_t 
{
    LOAD,
    PLAY,
    PAUSE,
    STOP,
    CLOSE,
	REFRESH,
};

#endif