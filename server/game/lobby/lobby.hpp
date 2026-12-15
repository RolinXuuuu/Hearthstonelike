#pragma once
#include "network/service.hpp"

namespace ember {
std::shared_ptr<Service> makeLobby(net::io_context&, const Options&);
}
