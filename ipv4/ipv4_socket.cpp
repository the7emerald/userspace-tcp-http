#include "ipv4_socket.h"

bool IPv4::validVersion(const std::uint8_t version) {
  return version == 4;
}

bool IPv4::isValidHeader(const IPv4Header& header) {
  return validVersion(header.version());
}
