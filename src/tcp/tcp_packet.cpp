#include <cstring>
#include <stdexcept>

#include "tcp_packet.h"
#include "../common/byte_utils.h"

std::size_t TCPPacket::toBuffer(std::uint32_t sourceAddress, std::uint32_t destinationAddress,
                                std::uint8_t *buffer) {
  std::size_t headerSize = header.getHeaderBytes();
  std::size_t length = headerSize + data.size();

  header.checksum = 0;
  header.toBuffer(buffer);
  if (!data.empty()) std::memcpy(buffer + headerSize, data.data(), data.size());

  std::uint32_t sum = pseudoHeaderSum(sourceAddress, destinationAddress, length);
  sum = addToSum(sum, buffer, length);
  header.checksum = static_cast<std::uint16_t>(~foldSum(sum));

  header.toBuffer(buffer);
  return length;
}

bool TCPPacket::fromBuffer(std::uint32_t sourceAddress, std::uint32_t destinationAddress,
                           const std::uint8_t *buffer, std::size_t bytesReceived) {

  std::uint32_t sum = pseudoHeaderSum(sourceAddress, destinationAddress, bytesReceived);
  sum = addToSum(sum, buffer, bytesReceived);
  if (foldSum(sum) != LOW_16_BITS) return false;

  if (!header.fromBuffer(buffer, bytesReceived)) return false;

  std::size_t headerSize = header.getHeaderBytes();
  data.assign(buffer + headerSize, buffer + bytesReceived);
  return true;
}

std::uint32_t TCPPacket::pseudoHeaderSum(std::uint32_t sourceAddress, std::uint32_t destinationAddress,
                                         std::size_t tcpLength) {
  std::uint32_t sum = 0;
  
  if (tcpLength > LOW_16_BITS) {
    throw std::runtime_error("TCP length exceeds 65535 bytes");
  }

  sum += (sourceAddress >> 16) + (sourceAddress & LOW_16_BITS);
  sum += (destinationAddress >> 16) + (destinationAddress & LOW_16_BITS);
  sum += PROTOCOL;
  sum += static_cast<std::uint16_t>(tcpLength);
  return sum;
}
