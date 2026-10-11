#include <cstddef>
#include <cstdint>

#include "tcp_send_buffer.h"

void SendBuffer::start(std::uint32_t firstSeqNum) {
  sentUnAcked = firstSeqNum;
  sendNext = firstSeqNum;
  bytes.clear();
}

std::size_t SendBuffer::append(const std::uint8_t *data, std::size_t length) {
  length = std::min(length, MAX_BUFFER_SIZE - bytes.size());

  bytes.insert(bytes.end(), data, data + length);
  return length;
}

std::vector<std::uint8_t> SendBuffer::nextSegment(std::size_t maxLength)  {
  std::size_t offset = bytesOnRoute();
  std::size_t length = std::min(maxLength, bytes.size() - offset);

  std::vector<std::uint8_t> segment(bytes.begin() + offset, bytes.begin() + offset + length);
  sendNext += length;
  return segment;
}

std::vector<std::uint8_t> SendBuffer::resendSegment(std::size_t maxLength) {
  std::size_t length = std::min(maxLength, bytesOnRoute());
  std::vector<std::uint8_t> segment(bytes.begin(), bytes.begin() + length);
  return segment;
}

bool SendBuffer::acknowledge(std::uint32_t ackNum) {
  std::uint32_t acked = ackNum - sentUnAcked;
  if (acked == 0 || acked > bytesOnRoute()) return false;

  bytes.erase(bytes.begin(), bytes.begin() + acked);
  sentUnAcked = ackNum;
  return true;
}