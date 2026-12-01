#include "server/challenge_generator.hpp"
#include <openssl/hmac.h>
#include <openssl/evp.h>

byte_stream generateHMAC(const std::string& secret, const std::string& message)
{
    uint32_t length = EVP_MAX_MD_SIZE;
    byte_stream hash(length);

    HMAC
    (
        EVP_sha256(),
        secret.data(),
        static_cast<int>(secret.size()),
        reinterpret_cast<const uint8_t*>(message.data()),
        message.size(),
        hash.data(),
        &length
    );

    hash.resize(length);
    return hash;
}