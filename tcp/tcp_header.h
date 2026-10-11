#ifndef TCP_HEADER_H
#define TCP_HEADER_H

#include <cstddef>
#include <cstdint>
#include <optional>

class TCPHeader {
public:

  static constexpr int MIN_HEADER_SIZE = 20;
  static constexpr int MAX_HEADER_SIZE = 60;

  std::uint16_t getSourcePort() const { return sourcePort; }
  std::uint16_t getDestinationPort() const { return destinationPort; }
  std::uint32_t getSeqNumber() const { return seqNumber; }
  std::uint32_t getAckNumber() const { return ackNumber; }
  std::uint16_t getWindowSize() const { return windowSize; }
  std::uint16_t getChecksum() const { return checksum; }
  std::optional<std::uint16_t> getMss() const { return mss; }

  std::uint8_t getDataOffset() const {
    return (dataOffsetReservedFlags >> 12) & 0x0F;
  }

  std::size_t getHeaderBytes() const { return getDataOffset() * 4; }

  std::uint8_t getFlags() const {
    return static_cast<std::uint8_t>(dataOffsetReservedFlags & 0xFF);
  }

  bool hasFlag(std::uint8_t flag) const {
    return (getFlags() & flag) != 0;
  }

  void setSourcePort(std::uint16_t value) { sourcePort = value; }
  void setDestinationPort(std::uint16_t value) { destinationPort = value; }
  void setSeqNumber(std::uint32_t value) { seqNumber = value; }
  void setAckNumber(std::uint32_t value) { ackNumber = value; }
  void setWindowSize(std::uint16_t value) { windowSize = value; }

  void setFlags(std::uint8_t flags) {
    dataOffsetReservedFlags = (dataOffsetReservedFlags & 0xFF00) | flags;
  }

  void setMss(std::uint16_t mssValue) {
    mss = mssValue;
    dataOffsetReservedFlags = (dataOffsetReservedFlags & 0x0FFF) | (((MIN_HEADER_SIZE + MSS_OPTION_LENGTH) / 4) << 12);
  }

  void toBuffer(std::uint8_t *buffer) const;
  bool fromBuffer(const std::uint8_t *buffer, std::size_t bytesReceived);

private:

  friend class TCPPacket;

  static constexpr std::uint8_t OPTION_END = 0;
  static constexpr std::uint8_t OPTION_NOP = 1;
  static constexpr std::uint8_t OPTION_MSS = 2;
  static constexpr std::uint8_t MSS_OPTION_LENGTH = 4;

  std::uint16_t sourcePort = 0;
  std::uint16_t destinationPort = 0;
  std::uint32_t seqNumber = 0;
  std::uint32_t ackNumber = 0;
  std::uint16_t dataOffsetReservedFlags = (MIN_HEADER_SIZE / 4) << 12; // Data offset in 4-byte words, reserved bits, and flags
  std::uint16_t windowSize = 0;
  std::uint16_t checksum = 0;
  std::uint16_t urgentPointer = 0;
  std::optional<std::uint16_t> mss = std::nullopt;

  template <typename T>
  static void putToBuffer(std::uint8_t *buffer, std::size_t &currentByte, T value);

  template <typename T>
  static void getFromBuffer(const std::uint8_t *buffer, std::size_t &currentByte, T &value);
};

enum TCPFlags {
  FIN = 0x01,
  SYN = 0x02,
  RST = 0x04,
  PSH = 0x08,
  ACK = 0x10,
  URG = 0x20,
};

#endif // TCP_HEADER_H
