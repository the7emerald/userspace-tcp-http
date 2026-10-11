#ifndef TCP_SEND_BUFFER_H
#define TCP_SEND_BUFFER_H

#include <deque>
#include <vector>
#include <cstdint>
#include <cstddef>
#include <algorithm>

class SendBuffer {
public:
  void start(std::uint32_t firstSeqNum);
  std::size_t append(const std::uint8_t *data, std::size_t length);
  std::vector<std::uint8_t> nextSegment(std::size_t maxLength);
  std::vector<std::uint8_t> resendSegment(std::size_t maxLength);
  bool acknowledge(std::uint32_t ackNum);

  std::uint32_t getSentUnAcked() const { return sentUnAcked; }
  std::uint32_t getSendNext() const { return sendNext; }
  std::size_t bytesOnRoute() const { return sendNext - sentUnAcked; }

private:
  static constexpr std::size_t MAX_BUFFER_SIZE = 128 * 1024;

  std::deque<std::uint8_t> bytes;
  std::uint32_t sentUnAcked = 0;
  std::uint32_t sendNext = 0;
};

#endif // TCP_SEND_BUFFER_H