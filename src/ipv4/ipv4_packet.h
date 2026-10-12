#ifndef IPV4_PACKET_H
#define IPV4_PACKET_H

#include <vector>
#include <cstdint>

#include "ipv4_header.h"

struct IPv4Packet {
  IPv4Header header;
  std::vector<std::uint8_t> data;
};

#endif // IPV4_PACKET_H