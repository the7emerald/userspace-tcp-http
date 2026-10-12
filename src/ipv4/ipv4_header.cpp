#include "ipv4_header.h"
#include "../common/byte_utils.h"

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
  std::uint8_t buffer[TOTAL_BYTES];
  checksum = 0;
  getBuffer(buffer);
  checksum = static_cast<std::uint16_t>(~foldSum(addToSum(0, buffer, TOTAL_BYTES)));
}

bool IPv4Header::isChecksumValid(const std::uint8_t *buffer, std::uint16_t headerSize) {
  return foldSum(addToSum(0, buffer, headerSize)) == LOW_16_BITS;
}
