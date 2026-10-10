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

  void getBuffer(std::uint8_t *buffer) const;
  bool fromBuffer(const std::uint8_t *buffer, std::size_t bytesReceived);
  void setChecksum();

private:

  bool isChecksumValid(const std::uint8_t *buffer, std::uint16_t headerSize);
  std::uint16_t computeCheckSum();

  template <typename T>
  static void putToBuffer(std::uint8_t *buffer, std::size_t &currentByte, T value);

  template <typename T>
  static void getFromBuffer(const std::uint8_t *buffer, std::size_t &currentByte, T &value);
};

#endif // IPV4_HEADER_H
