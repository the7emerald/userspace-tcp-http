#include <cstddef>
#include <cstdint>

#include "tcp_send_buffer.h"

void SendBuffer::start(std::uint32_t firstSeqNum) {
  firstUnAckedSeq = firstSeqNum;
  dataNext = firstSeqNum;
  sendMax = firstSeqNum;
  bytes.clear();
  finSent = false;
  finAcked = false;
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
  dataNext += length;
  if (static_cast<std::int32_t>(dataNext - sendMax) > 0) sendMax = dataNext;
  return segment;
}

std::vector<std::uint8_t> SendBuffer::resendSegment(std::size_t maxLength) {
  std::size_t length = std::min<std::size_t>(maxLength, sendMax - firstUnAckedSeq);
  std::vector<std::uint8_t> segment(bytes.begin(), bytes.begin() + length);
  return segment;
}

bool SendBuffer::acknowledge(std::uint32_t ackNum) {
  std::uint32_t acked = ackNum - getSentUnAcked();
  std::uint32_t outstanding = sendMax + (finSent ? 1 : 0) - getSentUnAcked();
  if (acked == 0 || acked > outstanding) return false;

  std::size_t dataAcked = std::min<std::size_t>(acked, sendMax - firstUnAckedSeq);
  bytes.erase(bytes.begin(), bytes.begin() + dataAcked);
  firstUnAckedSeq += dataAcked;
  if (static_cast<std::int32_t>(firstUnAckedSeq - dataNext) > 0) dataNext = firstUnAckedSeq;

  if (finSent && ackNum == getSendNext()) finAcked = true;
  return true;
}