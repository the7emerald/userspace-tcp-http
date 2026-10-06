#ifndef IPV4_HEADER_H
#define IPV4_HEADER_H

#include <cstdint>

struct IPv4Header {

  static constexpr int TOTAL_BYTES = 20;

  std::uint8_t versionHeaderLength;
  std::uint8_t typeOfService;
  std::uint16_t length;
  std::uint16_t id;
  std::uint16_t flags;
  std::uint8_t ttl;
  std::uint8_t upperLayerProtocol;
  std::uint16_t checksum;
  std::uint32_t sourceAddress;
  std::uint32_t destinationAddress;

  std::uint8_t version() const { return versionHeaderLength >> 4; }
  std::uint8_t headerLength() const { return versionHeaderLength & 0x0F; }
  
};

#endif // IPV4_HEADER_H