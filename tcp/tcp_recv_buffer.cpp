#include <algorithm>

#include "tcp_recv_buffer.h"

void RecvBuffer::start(std::uint32_t firstSeqNum) {
  dataNext = firstSeqNum;
  windowStart = firstSeqNum;
  window.clear();
  present.clear();
  finSeq.reset();
}

void RecvBuffer::append(std::uint32_t seqNum, const std::vector<std::uint8_t>& data) {
  std::uint32_t limit = std::min(dataNext - windowStart + ADVERTISED_WINDOW, MAX_BUFFER_SIZE);

  for (std::size_t byte = 0; byte < data.size(); ++byte) {
    std::uint32_t offset = seqNum + byte - windowStart;
    if (offset >= limit) continue;
    if (offset >= window.size()) {
      window.resize(offset + 1);
      present.resize(offset + 1, false);
    }
    window[offset] = data[byte];
    present[offset] = true;
  }

  while (dataNext - windowStart < window.size() && present[dataNext - windowStart]) {
    ++dataNext;
  }
}

std::vector<std::uint8_t> RecvBuffer::read(std::size_t maxLength) {
  std::vector<std::uint8_t> result;
  std::size_t bytesRead = 0;

  while (bytesRead < maxLength && !window.empty() && bytesRead < dataNext - windowStart) {
    result.push_back(window.front());
    window.pop_front();
    present.pop_front();
    ++bytesRead;
  }

  windowStart += bytesRead;
  return result;
}

