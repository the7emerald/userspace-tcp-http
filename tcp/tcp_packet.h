#ifndef TCP_PACKET_H
#define TCP_PACKET_H

#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#include "tcp_header.h"

class TCPPacket {
public:

  TCPHeader &getHeader() { return header; }
  const TCPHeader &getHeader() const { return header; }

  const std::vector<std::uint8_t> &getData() const { return data; }
  void setData(std::vector<std::uint8_t> value) { data = std::move(value); }

  std::size_t totalBytes() const { return header.getHeaderBytes() + data.size(); }

  std::size_t toBuffer(std::uint32_t sourceAddress, std::uint32_t destinationAddress, std::uint8_t *buffer);

  bool fromBuffer(std::uint32_t sourceAddress, std::uint32_t destinationAddress,
                  const std::uint8_t *buffer, std::size_t bytesReceived);

private:

  static constexpr std::uint8_t PROTOCOL = 6;
  static constexpr std::uint32_t LOW_16_BITS = 0xFFFF;

  TCPHeader header;
  std::vector<std::uint8_t> data;

  static std::uint32_t pseudoHeaderSum(std::uint32_t sourceAddress, std::uint32_t destinationAddress,
                                       std::size_t tcpLength);
  static std::uint32_t addToSum(std::uint32_t sum, const std::uint8_t *buffer, std::size_t length);
  static std::uint16_t foldSum(std::uint32_t sum);
};

#endif // TCP_PACKET_H
