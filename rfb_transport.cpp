#include "rfb_transport.hpp"
#include "rfb_connection.hpp"
#include <stdexcept>

namespace rfb {

std::unique_ptr<Transport> create_transport(TransportType type) {
    switch (type) {
        case TransportType::TCP:
            return std::make_unique<TCPTransport>();
        default:
            throw std::runtime_error("Unsupported transport type");
    }
}

}
