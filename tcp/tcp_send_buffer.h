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

  std::uint32_t getSendNext() const { return dataNext + (finSent ? 1 : 0); }

  std::uint32_t getSeqNum(bool isFin) const { return isFin ? dataNext : getSendNext(); }
  std::uint32_t getSentUnAcked() const { return firstUnAckedSeq + (finAcked ? 1 : 0); }

  std::size_t bytesOnRoute() const { return dataNext - firstUnAckedSeq; }
  std::uint32_t getSendMax() const { return sendMax; }
  bool isResending() const { return dataNext != sendMax; }
  void rewind() { dataNext = firstUnAckedSeq; }

  bool hasUnsent() const { return bytes.size() > bytesOnRoute(); }
  std::size_t unsentBytes() const { return bytes.size() - bytesOnRoute(); }

  bool getFinSent() const { return finSent; }
  bool getFinAcked() const { return finAcked; }
  void markFinSent() { finSent = true; }

private:
  static constexpr std::size_t MAX_BUFFER_SIZE = 128 * 1024;

  std::deque<std::uint8_t> bytes;
  std::uint32_t firstUnAckedSeq = 0;
  std::uint32_t dataNext = 0;
  std::uint32_t sendMax = 0;
  bool finSent = false;
  bool finAcked = false;
};

#endif // TCP_SEND_BUFFER_H
