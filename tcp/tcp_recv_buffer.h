#ifndef TCP_RECV_BUFFER_H
#define TCP_RECV_BUFFER_H

#include <deque>
#include <vector>

#include <cstdint>

class RecvBuffer {
public:
  void start(std::uint32_t firstSeqNum);
  void append(std::uint32_t seqNum, const std::vector<std::uint8_t>& data);
  std::vector<std::uint8_t> read(std::size_t maxLength);

  std::uint32_t getRecvNext() const { return recvNext; }
  
private:
  static constexpr std::size_t MAX_WINDOW_SIZE = 128 * 1024;  

  std::uint32_t recvNext;
  std::uint32_t windowStart;

  std::deque<uint8_t> window;
  std::deque<bool> present;
};

#endif // TCP_RECV_BUFFER_H