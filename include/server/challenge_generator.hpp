#ifndef CHALLENGE_GENERATOR_HPP
#define CHALLENGE_GENERATOR_HPP

#include <string>
#include <vector>

const std::string password = "I L0VE NINE-SOLS 67";

using byte_stream = std::vector<uint8_t>;
byte_stream generateHMAC(const std::string& secret, const std::string& message);
#endif