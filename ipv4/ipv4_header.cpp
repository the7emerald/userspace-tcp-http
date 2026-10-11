#include "ipv4_header.h"

template <typename T>
void IPv4Header::putToBuffer(std::uint8_t *buffer, std::size_t &currentByte, T value) {
  for (int byte = sizeof(T) - 1; byte >= 0; byte --) {
    buffer[currentByte + byte] = static_cast<std::uint8_t>(value & 0xFF);
    value >>= 8;
  }
  currentByte += sizeof(T);
}

template <typename T>
void IPv4Header::getFromBuffer(const std::uint8_t *buffer, std::size_t &currentByte, T &value) {
  value = 0;
  for (std::size_t byte = 0; byte < sizeof(T); byte ++) {
    value = static_cast<T>((value << 8) | buffer[currentByte + byte]);
  }
  currentByte += sizeof(T);
}

void IPv4Header::getBuffer(std::uint8_t *buffer) const {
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

bool IPv4Header::fromBuffer(const std::uint8_t *buffer, std::size_t bytesReceived) {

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

  if (getVersion() != 4) return false;
  if (getHeaderBytes() < TOTAL_BYTES || getHeaderBytes() > bytesReceived) return false;
  if (length < getHeaderBytes() || length > bytesReceived) return false;
  if (!isChecksumValid(buffer, getHeaderBytes())) return false;

  return true;
}

void IPv4Header::setChecksum() {
  checksum = computeCheckSum();
}

bool IPv4Header::isChecksumValid(const std::uint8_t *buffer, std::uint16_t headerSize) {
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

std::uint16_t IPv4Header::computeCheckSum() {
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
