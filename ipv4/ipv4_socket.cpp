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
  IPv4Header header {};
  header.versionHeaderLength = (4 << 4) | (IPv4Header::TOTAL_BYTES / 4);
  header.typeOfService = 0;

  if (packet.dataLength > MAX_PACKET_SIZE - IPv4Header::TOTAL_BYTES) {
    throw std::runtime_error("Packet exceeds maximum packet size");
  }
  header.length = static_cast<std::uint16_t>(IPv4Header::TOTAL_BYTES + packet.dataLength);

  header.id = nextId++;
  if (nextId == 0) nextId = 1;

  header.flags = 0x4000;
  header.ttl = packet.ttl;
  header.upperLayerProtocol = this->protocol;
  header.sourceAddress = packet.sourceAddress;
  header.destinationAddress = packet.destinationAddress;

  header.setChecksum();

  std::uint8_t buffer[MAX_PACKET_SIZE];
  header.getBuffer(buffer);
  std::memcpy(buffer + IPv4Header::TOTAL_BYTES, packet.data, packet.dataLength);

  sockaddr_in destination {};
  destination.sin_family = AF_INET;
  destination.sin_addr.s_addr = htonl(header.destinationAddress);

  ssize_t result = sendto(fd, buffer, packet.dataLength + IPv4Header::TOTAL_BYTES, 0, 
    reinterpret_cast<sockaddr*>(&destination), sizeof(destination));

  if (result < 0) {
    throw std::runtime_error(std::string("Failed to send packet: ") + std::strerror(errno));
  }

  return result;
}