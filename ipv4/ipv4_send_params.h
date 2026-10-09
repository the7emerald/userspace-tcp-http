#ifndef IPV4_SEND_PARAMS_H
#define IPV4_SEND_PARAMS_H

#include <cstdint>
#include <cstddef>

struct IPv4SendParams {
  std::uint32_t sourceAddress {};
  std::uint32_t destinationAddress {};
  std::uint8_t ttl = 64;
  const std::uint8_t *data {};
  std::size_t dataLength = 0;

};

#endif // IPV4_SEND_PARAMS_H