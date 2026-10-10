#ifndef IPV4_HEADER_H
#define IPV4_HEADER_H

#include <cstddef>
#include <cstdint>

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
  std::uint8_t headerBytes() const { return (versionHeaderLength & 0x0F) * 4; }

  void getBuffer(std::uint8_t *buffer) const {
    std::size_t currentByte = 0;
    putToBuffer(buffer, currentByte, versionHeaderLength);
    putToBuffer(buffer, currentByte, typeOfService);
    putToBuffer(buffer, currentByte, length);
    putToBuffer(buffer, currentByte, id);
    putToBuffer(buffer, currentByte, flags);
    putToBuffer(buffer, currentByte, ttl);
    putToBuffer(buffer, currentByte, upperLayerProtocol);
    putToBuffer(buffer, currentByte, checksum);
    putToBuffer(buffer, currentByte, sourceAddress);
    putToBuffer(buffer, currentByte, destinationAddress);
  }

  bool fromBuffer(const std::uint8_t *buffer, std::size_t bytesReceived) {

    if (bytesReceived < TOTAL_BYTES) return false;

    std::size_t currentByte = 0;
    getFromBuffer(buffer, currentByte, versionHeaderLength);
    getFromBuffer(buffer, currentByte, typeOfService);
    getFromBuffer(buffer, currentByte, length);
    getFromBuffer(buffer, currentByte, id);
    getFromBuffer(buffer, currentByte, flags);
    getFromBuffer(buffer, currentByte, ttl);
    getFromBuffer(buffer, currentByte, upperLayerProtocol);
    getFromBuffer(buffer, currentByte, checksum);
    getFromBuffer(buffer, currentByte, sourceAddress);
    getFromBuffer(buffer, currentByte, destinationAddress);

    if (version() != 4) return false;
    if (headerBytes() < TOTAL_BYTES || headerBytes() > bytesReceived) return false;
    if (length < headerBytes() || length > bytesReceived) return false;
    if (!isChecksumValid(buffer, headerBytes())) return false;

    return true;
  }
  
  void setChecksum() {
    checksum = computeCheckSum();
  }

private:

  bool isChecksumValid(const std::uint8_t *buffer, std::uint16_t headerSize) {
    std::uint32_t sum = 0;
    std::uint16_t currentByte = 0;
    while (currentByte + 1 < headerSize) {
      sum += (buffer[currentByte] << 8) | buffer[currentByte + 1];
      currentByte += 2;
    }

    while (sum >> 16) {
      sum = (sum & LOW_16_BITS) + (sum >> 16);
    }
    return (sum == LOW_16_BITS);
  }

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

  template <typename T>
  static void putToBuffer(std::uint8_t *buffer, std::size_t &currentByte, T value) {
    for (int byte = sizeof(T) - 1; byte >= 0; byte --) {
      buffer[currentByte + byte] = static_cast<std::uint8_t>(value & 0xFF);
      value >>= 8;
    }
    currentByte += sizeof(T);
  }

  template <typename T>
  static void getFromBuffer(const std::uint8_t *buffer, std::size_t &currentByte, T &value) {
    value = 0;
    for (std::size_t byte = 0; byte < sizeof(T); byte ++) {
      value = static_cast<T>((value << 8) | buffer[currentByte + byte]);
    }
    currentByte += sizeof(T);
  }
};

#endif // IPV4_HEADER_H