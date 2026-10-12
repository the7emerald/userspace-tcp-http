#ifndef TCP_CONNECTION_MANAGER_H
#define TCP_CONNECTION_MANAGER_H

#include <cstdint>
#include <map>
#include <unordered_map>
#include <set>
#include <fstream>
#include <random>
#include <chrono>
#include <string>

#include "../ipv4/ipv4_socket.h"
#include "../ipv4/ipv4_send_params.h"
#include "tcp_connection.h"
#include "tcp_packet.h"

class TCPConnectionManager {
public:
  TCPConnectionManager();

  int connect(std::uint32_t remoteAddress, std::uint16_t remotePort);
  void listen(std::uint16_t localPort);
  void unlisten(std::uint16_t localPort);
  int accept(std::uint16_t localPort, int timeoutMs = -1);
  std::vector<std::uint8_t> recv(int fd, int timeoutMs = -1);
  ssize_t send(int fd, const std::uint8_t *data, std::size_t length);
  bool isEndOfStream(int fd);
  bool isClosed(int fd);
  void close(int fd);
  bool openLog(const std::string &path);
  bool hasLogError() const;

private:
  static constexpr std::uint16_t CLIENT_PORT_MIN = 61000;
  static constexpr std::uint16_t CLIENT_PORT_MAX = 65535;
  static constexpr std::uint16_t OUR_MSS = 1460;
  static constexpr std::uint16_t DEFAULT_MSS = 536;
  static constexpr std::uint16_t RECEIVE_WINDOW = 65535;
  static constexpr std::uint32_t INITIAL_CWND_SEGMENTS = 2;
  static constexpr std::uint32_t DUP_ACK_THRESHOLD = 3;

  static constexpr std::chrono::seconds RETRANSMIT_TIMEOUT {1};
  static constexpr std::chrono::milliseconds MIN_DATA_TIMEOUT {200};
  static constexpr std::chrono::seconds HANDSHAKE_TIMEOUT {6};
  static constexpr std::chrono::seconds SEND_TIMEOUT {10};

  using Clock = std::chrono::steady_clock;

  std::mt19937 randomiser {std::random_device{}()};
  std::set<std::uint16_t> listeningPorts;

  IPv4 ipv4 {IPPROTO_TCP};

  int nextFd = 1;

  std::map<ConnectionTuple, int> connectionToFd;
  std::unordered_map<int, TCPConnection> fdToConnection;

  std::ofstream logFile;
  bool logError = false;

  int addConnection(ConnectionTuple tuple, State state);
  bool removeConnection(ConnectionTuple tuple);
  int getFdForConnection(ConnectionTuple tuple);
  TCPConnection* getConnectionForFd(int fd);
  std::uint16_t sendPacket(TCPConnection &connection, TCPPacket &packet);
  void logSegment(const char *direction, std::uint32_t source, std::uint32_t destination,
                  std::uint8_t ttl, std::uint16_t id, const TCPPacket &packet);

  static std::string addressToString(std::uint32_t address);
  static std::optional<std::uint32_t> localAddressFor(std::uint32_t remoteAddress);
  static int msUntilTimeout(Clock::time_point deadline);
  static std::optional<TCPPacket> IPToTCPPacket(const IPv4Packet &packet);

  void step(std::optional<Clock::time_point> deadline);
  void dispatch(const IPv4Packet &ipPacket);
  void handleSegment(TCPConnection &connection, const TCPPacket &packet);

  std::optional<Clock::time_point> nextTimer() const;
  void checkTimers();
  void onRetransmitTimeout(TCPConnection &connection);
  void updateRtt(TCPConnection &connection, std::uint32_t ackNumber);
  static Clock::duration retransmitTimeout(const TCPConnection &connection);

  void sendFlags(TCPConnection &connection, std::uint8_t flags, bool mss);
  void handleSynSent(TCPConnection &connection, const TCPPacket &packet);
  void handleSynRecv(TCPConnection &connection, const TCPPacket &packet);
  void handleConnected(TCPConnection &connection, const TCPPacket &packet);

  void sendData(TCPConnection &connection);
  void sendDataSegment(TCPConnection &connection, std::uint32_t seq, std::vector<std::uint8_t> payload);

  void startCongestionControl(TCPConnection &connection);
  void onNewAck(TCPConnection &connection, std::uint32_t ackNumber, std::uint32_t bytesAcked);
  void onDuplicateAck(TCPConnection &connection);
  void onCongestionTimeout(TCPConnection &connection);
};

#endif // TCP_CONNECTION_MANAGER_H
