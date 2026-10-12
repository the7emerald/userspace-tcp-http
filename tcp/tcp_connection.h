#ifndef TCP_CONNECTION_H
#define TCP_CONNECTION_H

#include <chrono>
#include <optional>

#include "tcp_connection_tuple.h"
#include "tcp_recv_buffer.h"
#include "tcp_send_buffer.h"

enum class State {
  CLOSED, 
  SYN_SENT,
  ESTABLISHED,
  FIN_WAIT_1,
  FIN_WAIT_2,
  SYN_RCVD,
  CLOSE_WAIT,
  LAST_ACK,
};

struct TCPConnection {
  using TimePoint = std::chrono::steady_clock::time_point;
  using Duration = std::chrono::steady_clock::duration;

  ConnectionTuple tuple {};
  State state {State::CLOSED};

  std::uint32_t isn = 0;

  std::uint16_t peerMSS = 0;
  std::uint16_t peerWindow = 0;
  std::uint16_t previousPeerWindow = 0;
  std::uint32_t cwnd = 0;
  std::uint32_t ssthresh = 0;
  std::uint32_t ackedThisRound = 0;
  std::uint32_t dupAckCount = 0;
  bool inFastRecovery = false;
  std::uint32_t recoverySeq = 0;

  std::optional<Duration> estimatedRtt;
  Duration devRtt {};
  Duration timeoutInterval = std::chrono::seconds(1);
  std::optional<std::uint32_t> timedAck;
  TimePoint timedSentAt {};

  RecvBuffer recvBuffer;
  SendBuffer sendBuffer;

  bool synAckSent = false;

  bool accepted = false;

  std::optional<TimePoint> retransmitAt;
  std::optional<TimePoint> giveUpAt;
};

#endif // TCP_CONNECTION_H