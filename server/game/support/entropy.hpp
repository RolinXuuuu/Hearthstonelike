#pragma once
#include <cstdint>
#include <stdexcept>
#include <openssl/rand.h>

namespace ember {
// Only the hosting service creates room IDs, credentials and game seeds.
inline uint64_t entropy() {
    uint64_t value{};
    if(RAND_bytes(reinterpret_cast<unsigned char*>(&value),sizeof(value))!=1)
        throw std::runtime_error("entropy unavailable");
    return value;
}
}
