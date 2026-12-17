#include "replay/snapshot.hpp"
#include "replay/fields.hpp"
#include <sstream>
#include <stdexcept>
#include <utility>
#include <cereal/archives/portable_binary.hpp>
#include <cereal/types/array.hpp>
#include <cereal/types/string.hpp>
#include <cereal/types/utility.hpp>
#include <cereal/types/variant.hpp>
#include <cereal/types/vector.hpp>
#include "support/digest.hpp"

namespace ember {
std::string snapshot(const State& s) {
    std::ostringstream out(std::ios::binary);
    cereal::PortableBinaryOutputArchive ar(out, cereal::PortableBinaryOutputArchive::Options::LittleEndian());
    ar(snapshotFormat,s);
    return std::move(out).str();
}
State restore(const std::string& bytes) {
    std::istringstream in(bytes, std::ios::binary);
    cereal::PortableBinaryInputArchive ar(in);
    uint32_t format{};
    ar(format);
    if(format!=snapshotFormat) throw std::runtime_error("unsupported snapshot format");
    State s;
    ar(s);
    if (in.peek() != std::char_traits<char>::eof()) throw std::runtime_error("trailing snapshot data");
    return s;
}
std::string hash(const State& s) { return digest(snapshot(s)); }
std::string eventHash(const Events& events) {
    std::ostringstream out(std::ios::binary);
    cereal::PortableBinaryOutputArchive ar(out,cereal::PortableBinaryOutputArchive::Options::LittleEndian());
    ar(snapshotFormat,events);
    return digest(std::move(out).str());
}
}
