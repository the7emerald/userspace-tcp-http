#ifndef CONNECTION_TUPLE_H
#define CONNECTION_TUPLE_H

#include <cstdint>

// Immutable: it is used as a map key, so it has no setters
class ConnectionTuple {
public:
  ConnectionTuple() = default;
  ConnectionTuple(std::uint32_t localAddress, std::uint16_t localPort,
                  std::uint32_t remoteAddress, std::uint16_t remotePort)
    : localAddress(localAddress), localPort(localPort),
      remoteAddress(remoteAddress), remotePort(remotePort) {}

  std::uint32_t getLocalAddress() const { return localAddress; }
  std::uint16_t getLocalPort() const { return localPort; }
  std::uint32_t getRemoteAddress() const { return remoteAddress; }
  std::uint16_t getRemotePort() const { return remotePort; }

  bool operator==(const ConnectionTuple &other) const {
    return localAddress == other.localAddress &&
           localPort == other.localPort &&
           remoteAddress == other.remoteAddress &&
           remotePort == other.remotePort;
  }

  bool operator<(const ConnectionTuple &other) const {
    if (localAddress != other.localAddress) return localAddress < other.localAddress;
    if (localPort != other.localPort) return localPort < other.localPort;
    if (remoteAddress != other.remoteAddress) return remoteAddress < other.remoteAddress;
    return remotePort < other.remotePort;
  }

private:
  std::uint32_t localAddress = 0;
  std::uint16_t localPort = 0;
  std::uint32_t remoteAddress = 0;
  std::uint16_t remotePort = 0;
};

#endif // CONNECTION_TUPLE_H
