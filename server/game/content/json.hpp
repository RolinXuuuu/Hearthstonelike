#pragma once
#include <cstdint>
#include <limits>
#include <nlohmann/json.hpp>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

namespace ember::content {
using Json=nlohmann::json;

// Match the exporter. Default JSON conversions silently truncate fractions,
// narrow large IDs and accept duplicate keys with last-write-wins semantics.
inline Json parse(const std::string& text) {
    std::vector<std::set<std::string>> keys;
    return Json::parse(text,[&](int,Json::parse_event_t event,Json& value) {
        using Event=Json::parse_event_t;
        if(event==Event::object_start) keys.emplace_back();
        if(event==Event::object_end) keys.pop_back();
        if(event==Event::key && !keys.back().insert(value.get<std::string>()).second)
            throw std::invalid_argument("duplicate content key: "+value.get<std::string>());
        return true;
    });
}

inline int integer(const Json& value,const std::string& field) {
    constexpr int limit=std::numeric_limits<int>::max();
    if(!value.is_number_integer() || (value.is_number_unsigned()
            ? value.get<std::uint64_t>()>limit
            : value.get<std::int64_t>()<std::numeric_limits<int>::min() || value.get<std::int64_t>()>limit))
        throw std::invalid_argument("invalid integer: "+field);
    return value.get<int>();
}

inline void integers(const Json& values,const std::string& field) {
    if(!values.is_array()) throw std::invalid_argument("invalid array: "+field);
    for(const auto& value:values) integer(value,field);
}
}
