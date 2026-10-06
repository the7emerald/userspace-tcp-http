#ifndef IPV4_SOCKET_H
#define IPV4_SOCKET_H

// Network headers
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <cerrno>
#include <cstring>
#include <stdexcept>

#include "ipv4_header.h"

class IPv4 {
public:
  IPv4();
  ~IPv4();
  ssize_t send(IPv4Header &header, const std::uint8_t *data, const size_t dataLength);

private:
  static constexpr int enable = 1;
  static constexpr int disable = 0;

  static constexpr int MAX_PACKET_SIZE = 65535;

  int fd;
};

#endif // IPV4_SOCKET_H