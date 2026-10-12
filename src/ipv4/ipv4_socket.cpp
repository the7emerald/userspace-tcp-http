#include "ipv4_socket.h"

IPv4::IPv4(std::uint8_t protocol) {
  fd = socket(AF_INET, SOCK_RAW, protocol);
  this->protocol = protocol;
  if (fd < 0) {
    throw std::runtime_error(std::string("Failed to create raw socket: ") + std::strerror(errno));
  }
  if (setsockopt(fd, IPPROTO_IP, IP_HDRINCL, &enable, sizeof(enable)) < 0) {
    int err = errno;
    close(fd);
    throw std::runtime_error(std::string("Failed to set IP_HDRINCL: ") + std::strerror(err));
  }
}

IPv4::~IPv4() {
  if (fd >= 0) {
    close(fd);
  }
}

std::uint16_t IPv4::send(const IPv4SendParams &packet) {
  IPv4Header header;

  if (packet.dataLength > MAX_SEND_SIZE - IPv4Header::TOTAL_BYTES) {
    throw std::runtime_error("Packet exceeds maximum packet size");
  }
  header.setLength(static_cast<std::uint16_t>(IPv4Header::TOTAL_BYTES + packet.dataLength));

  header.setId(nextId++);
  if (nextId == 0) nextId = 1;

  header.setFlags(IPv4Header::DONT_FRAGMENT);
  header.setTtl(packet.ttl);
  header.setProtocol(this->protocol);
  header.setSourceAddress(packet.sourceAddress);
  header.setDestinationAddress(packet.destinationAddress);

  header.setChecksum();

  std::uint8_t buffer[MAX_SEND_SIZE];
  header.getBuffer(buffer);
  std::memcpy(buffer + IPv4Header::TOTAL_BYTES, packet.data, packet.dataLength);

  sockaddr_in destination {};
  destination.sin_family = AF_INET;
  destination.sin_addr.s_addr = htonl(header.getDestinationAddress());

  if (sendto(fd, buffer, packet.dataLength + IPv4Header::TOTAL_BYTES, 0,
             reinterpret_cast<sockaddr*>(&destination), sizeof(destination)) < 0) {
    std::cerr << "sendto: " << std::strerror(errno) << std::endl;
  }

  return header.getId();
}

std::optional<IPv4Packet> IPv4::receive(const int timeout) {
  pollfd pfd {};
  pfd.fd = fd;
  pfd.events = POLLIN;

  int pollResult = poll(&pfd, 1, timeout);

  if (pollResult <= 0) {
    return std::nullopt;
  }

  std::uint8_t buffer[MAX_PACKET_SIZE];
  ssize_t bytesReceived = recvfrom(fd, buffer, MAX_PACKET_SIZE, MSG_DONTWAIT, nullptr, nullptr);

  if (bytesReceived < 0) {
    return std::nullopt;
  }

  IPv4Packet packet;

  if (!packet.header.fromBuffer(buffer, bytesReceived)) {
    return std::nullopt;
  }

  std::size_t dataLength = packet.header.getLength() - packet.header.getHeaderBytes();
  std::uint8_t* dataStart = buffer + packet.header.getHeaderBytes();
  packet.data.assign(dataStart, dataStart + dataLength);

  return packet;
}