#include "support/digest.hpp"
#include <openssl/sha.h>

namespace ember {
std::string digest(std::string_view data) {
    unsigned char buf[SHA256_DIGEST_LENGTH];
    SHA256(reinterpret_cast<const unsigned char*>(data.data()),data.size(),buf);
    static constexpr char digits[] = "0123456789abcdef";
    std::string result;
    result.reserve(2 * sizeof(buf));
    for(auto b:buf) { result += digits[b>>4]; result += digits[b&15]; }
    return result;
}
}
