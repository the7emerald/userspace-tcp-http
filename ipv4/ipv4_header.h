#ifndef IPV4_HEADER_H
#define IPV4_HEADER_H

#include <cstddef>
#include <cstdint>

class IPv4Header {
public:

  static constexpr int TOTAL_BYTES = 20;
  static constexpr std::uint16_t DONT_FRAGMENT = 0x4000;

  std::uint8_t getVersion() const { return versionHeaderLength >> 4; }
  std::uint8_t getHeaderBytes() const { return (versionHeaderLength & 0x0F) * 4; }
  std::uint16_t getLength() const { return length; }
  std::uint16_t getId() const { return id; }
  std::uint8_t getTtl() const { return ttl; }
  std::uint8_t getProtocol() const { return upperLayerProtocol; }
  std::uint32_t getSourceAddress() const { return sourceAddress; }
  std::uint32_t getDestinationAddress() const { return destinationAddress; }

  void setLength(std::uint16_t value) { length = value; }
  void setId(std::uint16_t value) { id = value; }
  void setFlags(std::uint16_t value) { flags = value; }
  void setTtl(std::uint8_t value) { ttl = value; }
  void setProtocol(std::uint8_t value) { upperLayerProtocol = value; }
  void setSourceAddress(std::uint32_t value) { sourceAddress = value; }
  void setDestinationAddress(std::uint32_t value) { destinationAddress = value; }

  void getBuffer(std::uint8_t *buffer) const;
  bool fromBuffer(const std::uint8_t *buffer, std::size_t bytesReceived);
  void setChecksum();

private:

  static constexpr int LOW_16_BITS = 0xFFFF;

  std::uint8_t versionHeaderLength = (4 << 4) | (TOTAL_BYTES / 4);
  std::uint8_t typeOfService = 0;
  std::uint16_t length = 0;
  std::uint16_t id = 0;
  std::uint16_t flags = 0;
  std::uint8_t ttl = 0;
  std::uint8_t upperLayerProtocol = 0;
  std::uint16_t checksum = 0;
  std::uint32_t sourceAddress = 0;
  std::uint32_t destinationAddress = 0;

  bool isChecksumValid(const std::uint8_t *buffer, std::uint16_t headerSize);
  std::uint16_t computeCheckSum();

  template <typename T>
  static void putToBuffer(std::uint8_t *buffer, std::size_t &currentByte, T value);

  template <typename T>
  static void getFromBuffer(const std::uint8_t *buffer, std::size_t &currentByte, T &value);
};

#endif // IPV4_HEADER_H
