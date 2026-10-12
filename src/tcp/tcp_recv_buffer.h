#ifndef TCP_RECV_BUFFER_H
#define TCP_RECV_BUFFER_H

#include <cstddef>
#include <cstdint>
#include <deque>
#include <optional>
#include <vector>

class RecvBuffer {
public:
  static constexpr std::uint16_t ADVERTISED_WINDOW = 65535;

  void start(std::uint32_t firstSeqNum);
  void append(std::uint32_t seqNum, const std::vector<std::uint8_t>& data);
  std::vector<std::uint8_t> read(std::size_t maxLength);

  std::uint32_t getRecvNext() const { return dataNext + (finReached() ? 1 : 0); }

  bool hasData() const { return dataNext != windowStart; }

  void setFin(std::uint32_t seq) { finSeq = seq; }
  bool finReached() const { return finSeq && dataNext == *finSeq; }
  bool isFinished() const { return finReached() && !hasData(); }

private:
  static constexpr std::uint32_t MAX_BUFFER_SIZE = 1024 * 1024;

  std::uint32_t dataNext = 0;
  std::uint32_t windowStart = 0;

  std::deque<std::uint8_t> window;
  std::deque<bool> present;

  std::optional<std::uint32_t> finSeq;
};

#endif // TCP_RECV_BUFFER_H
