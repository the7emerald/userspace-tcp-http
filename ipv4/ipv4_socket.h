#ifndef IPV4_SOCKET_H
#define IPV4_SOCKET_H

#include "ipv4_header.h"

class IPv4 {
public:
  bool isValidHeader(const IPv4Header& header);

private:
  inline bool validVersion(const std::uint8_t version);
};

#endif // IPV4_SOCKET_H