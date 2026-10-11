#include "tcp_header.h"

template <typename T>
void TCPHeader::putToBuffer(std::uint8_t *buffer, std::size_t &currentByte, T value) {
  for (int byte = sizeof(T) - 1; byte >= 0; byte --) {
    buffer[currentByte + byte] = static_cast<std::uint8_t>(value & 0xFF);
    value >>= 8;
  }
  currentByte += sizeof(T);
}

template <typename T>
void TCPHeader::getFromBuffer(const std::uint8_t *buffer, std::size_t &currentByte, T &value) {
  value = 0;
  for (std::size_t byte = 0; byte < sizeof(T); byte ++) {
    value = static_cast<T>((value << 8) | buffer[currentByte + byte]);
  }
  currentByte += sizeof(T);
}

void TCPHeader::toBuffer(std::uint8_t *buffer) const {
  std::size_t currentByte = 0;
  putToBuffer(buffer, currentByte, sourcePort);
  putToBuffer(buffer, currentByte, destinationPort);
  putToBuffer(buffer, currentByte, seqNumber);
  putToBuffer(buffer, currentByte, ackNumber);
  putToBuffer(buffer, currentByte, dataOffsetReservedFlags);
  putToBuffer(buffer, currentByte, windowSize);
  putToBuffer(buffer, currentByte, checksum);
  putToBuffer(buffer, currentByte, urgentPointer);
  
  // Only write MSS if the data offset leaves room for it, so we never write past getDataOffset() * 4
  if (mss.has_value() && getDataOffset() * 4 >= MIN_HEADER_SIZE + MSS_OPTION_LENGTH) {
    putToBuffer(buffer, currentByte, OPTION_MSS);
    putToBuffer(buffer, currentByte, MSS_OPTION_LENGTH);
    putToBuffer(buffer, currentByte, mss.value());
  }
}

bool TCPHeader::fromBuffer(const std::uint8_t *buffer, std::size_t bytesReceived) {
  if (bytesReceived < MIN_HEADER_SIZE) return false;

  std::size_t currentByte = 0;
  getFromBuffer(buffer, currentByte, sourcePort);
  getFromBuffer(buffer, currentByte, destinationPort);
  getFromBuffer(buffer, currentByte, seqNumber);
  getFromBuffer(buffer, currentByte, ackNumber);
  getFromBuffer(buffer, currentByte, dataOffsetReservedFlags);
  getFromBuffer(buffer, currentByte, windowSize);
  getFromBuffer(buffer, currentByte, checksum);
  getFromBuffer(buffer, currentByte, urgentPointer);

  std::size_t headerSize = getDataOffset() * 4;
  if (headerSize < MIN_HEADER_SIZE || headerSize > bytesReceived) return false;

  mss.reset();
  while (currentByte < headerSize) {
    std::uint8_t kind = buffer[currentByte];

    if (kind == OPTION_END) break;
    if (kind == OPTION_NOP) {
      currentByte ++;
      continue;
    }

    if (currentByte + 1 >= headerSize) return false;
    std::uint8_t length = buffer[currentByte + 1];
    if (length < 2 || currentByte + length > headerSize) return false;

    if (kind == OPTION_MSS && length == MSS_OPTION_LENGTH) {
      std::size_t valueByte = currentByte + 2;
      std::uint16_t mssValue;
      getFromBuffer(buffer, valueByte, mssValue);
      mss = mssValue;
    }
    currentByte += length;
  }

  return true;
}
