#ifndef IPV4_HEADER_H
#define IPV4_HEADER_H

#include <arpa/inet.h>
#include <cstddef>
#include <cstdint>
#include <cstring>

struct IPv4Header {

  static constexpr int TOTAL_BYTES = 20;
  static constexpr int LOW_16_BITS = 0xFFFF;

  std::uint8_t versionHeaderLength;
  std::uint8_t typeOfService;
  std::uint16_t length;
  std::uint16_t id;
  std::uint16_t flags;
  std::uint8_t ttl;
  std::uint8_t upperLayerProtocol;
  std::uint16_t checksum;
  std::uint32_t sourceAddress;
  std::uint32_t destinationAddress;

  std::uint8_t version() const { return versionHeaderLength >> 4; }
  std::uint8_t headerWordCount() const { return versionHeaderLength & 0x0F; }

  void getBuffer(std::uint8_t *buffer) const {
    std::size_t currentByte = 0;
    put(buffer, currentByte, versionHeaderLength);
    put(buffer, currentByte, typeOfService);
    put(buffer, currentByte, length);
    put(buffer, currentByte, id);
    put(buffer, currentByte, flags);
    put(buffer, currentByte, ttl);
    put(buffer, currentByte, upperLayerProtocol);
    put(buffer, currentByte, checksum);
    put(buffer, currentByte, sourceAddress);
    put(buffer, currentByte, destinationAddress);
  }
  
  void setChecksum() {
    checksum = computeCheckSum();
  }

  bool isValid(const std::size_t dataLength = 0) const {
    if (version() != 4 || headerWordCount() != TOTAL_BYTES / 4) {
      return false;
    }
    if (dataLength == 0) {
      return length >= TOTAL_BYTES;
    }
    return length == TOTAL_BYTES + dataLength;
  }

private:

  std::uint16_t computeCheckSum() {
    std::uint32_t sum = 0;
    sum += (versionHeaderLength << 8) + typeOfService;
    sum += length;
    sum += id;
    sum += flags;
    sum += (ttl << 8) + upperLayerProtocol;
    sum += (sourceAddress >> 16) + (sourceAddress & LOW_16_BITS);
    sum += (destinationAddress >> 16) + (destinationAddress & LOW_16_BITS);

    while (sum >> 16) {
      sum = (sum & LOW_16_BITS) + (sum >> 16);
    }
    return static_cast<std::uint16_t>(~sum);
  }

  // Need explicit functions intead of simply memcpy due to endianness.
  void put(std::uint8_t *buffer, std::size_t &currentByte, std::uint8_t value) const {
    buffer[currentByte] = value;
    currentByte += sizeof(value);
  }

  void put(std::uint8_t *buffer, std::size_t &currentByte, std::uint16_t value) const {
    std::uint16_t networkOrder = htons(value);
    std::memcpy(buffer + currentByte, &networkOrder, sizeof(networkOrder));
    currentByte += sizeof(networkOrder);
  }

  void put(std::uint8_t *buffer, std::size_t &currentByte, std::uint32_t value) const {
    std::uint32_t networkOrder = htonl(value);
    std::memcpy(buffer + currentByte, &networkOrder, sizeof(networkOrder));
    currentByte += sizeof(networkOrder);
  }
};

#endif // IPV4_HEADER_H