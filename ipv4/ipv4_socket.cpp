#include "ipv4_socket.h"

IPv4::IPv4() {
  fd = socket(AF_INET, SOCK_RAW, IPPROTO_TCP);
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

ssize_t IPv4::send(IPv4Header &header, const std::uint8_t *data, const size_t dataLength) {
  if (!header.isValid(dataLength)) {
    throw std::runtime_error("Invalid IPv4 header for this data");
  }
  if (header.length > MAX_PACKET_SIZE) {
    throw std::runtime_error("Packet exceeds maximum packet size");
  }

  header.setChecksum();

  std::uint8_t buffer[MAX_PACKET_SIZE];
  header.getBuffer(buffer);
  std::memcpy(buffer + IPv4Header::TOTAL_BYTES, data, dataLength);

  sockaddr_in destination {};
  destination.sin_family = AF_INET;
  destination.sin_addr.s_addr = htonl(header.destinationAddress);
  
  return sendto(fd, buffer, dataLength + IPv4Header::TOTAL_BYTES, 0, 
    reinterpret_cast<sockaddr*>(&destination), sizeof(destination));
}