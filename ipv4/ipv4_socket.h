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
#include "ipv4_send_params.h"

class IPv4 {
public:
  explicit IPv4(std::uint8_t protocol);
  ~IPv4();
  std::uint16_t send(const IPv4SendParams &packet);

private:
  static constexpr int enable = 1;
  static constexpr int disable = 0;
  
  static inline std::uint16_t nextId = 1;

  std::uint8_t protocol;

  static constexpr int MAX_PACKET_SIZE = 65535;

  int fd;
};

#endif // IPV4_SOCKET_H