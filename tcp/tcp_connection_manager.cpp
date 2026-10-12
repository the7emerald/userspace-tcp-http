#include <algorithm>
#include <iomanip>

#include "tcp_connection_manager.h"

TCPConnectionManager::TCPConnectionManager() {}

int TCPConnectionManager::addConnection(ConnectionTuple tuple, State state) {
  if (connectionToFd.find(tuple) != connectionToFd.end()) return -1;

  int fd = nextFd++;
  connectionToFd[tuple] = fd;
  fdToConnection[fd] = {tuple, state};
  return fd;
}

bool TCPConnectionManager::removeConnection(ConnectionTuple tuple) {
  auto it = connectionToFd.find(tuple);
  if (it == connectionToFd.end()) return false;

  int fd = it->second;
  connectionToFd.erase(it);
  fdToConnection.erase(fd);
  return true;
}

int TCPConnectionManager::getFdForConnection(ConnectionTuple tuple) {
  auto it = connectionToFd.find(tuple);
  if (it == connectionToFd.end()) return -1;
  return it->second;
}

TCPConnection* TCPConnectionManager::getConnectionForFd(int fd) {
  auto it = fdToConnection.find(fd);
  if (it == fdToConnection.end()) return nullptr;
  return &(it->second);
}

std::uint16_t TCPConnectionManager::sendPacket(TCPConnection &connection, TCPPacket &packet) {
  const ConnectionTuple &tuple = connection.tuple;
  packet.getHeader().setSourcePort(tuple.getLocalPort());
  packet.getHeader().setDestinationPort(tuple.getRemotePort());

  std::vector<std::uint8_t> buffer(packet.totalBytes());
  std::size_t length = packet.toBuffer(tuple.getLocalAddress(), tuple.getRemoteAddress(), buffer.data());

  IPv4SendParams sendParams;
  sendParams.sourceAddress = tuple.getLocalAddress();
  sendParams.destinationAddress = tuple.getRemoteAddress();
  sendParams.data = buffer.data();
  sendParams.dataLength = length;

  std::uint16_t id = ipv4.send(sendParams);
  logSegment("SEND", tuple.getLocalAddress(), tuple.getRemoteAddress(), sendParams.ttl, id, packet);
  return id;
}

bool TCPConnectionManager::openLog(const std::string &path) {
  logFile.open(path, std::ios::out | std::ios::trunc);
  logError = !logFile.is_open();
  return !logError;
}

bool TCPConnectionManager::hasLogError() const {
  return logError;
}

void TCPConnectionManager::logSegment(const char *direction, std::uint32_t source, std::uint32_t destination,
                                      std::uint8_t ttl, std::uint16_t id, const TCPPacket &packet) {
  if (!logFile.is_open()) return;

  const TCPHeader &header = packet.getHeader();
  std::optional<std::uint16_t> mss = header.getMss();

  logFile << direction << ' ' << addressToString(source) << ':' << header.getSourcePort() << " > "
          << addressToString(destination) << ':' << header.getDestinationPort()
          << " ttl=" << static_cast<int>(ttl) << " id=" << id
          << " seq=" << header.getSeqNumber() << " ack=" << header.getAckNumber()
          << " flags=0x" << std::hex << std::setw(2) << std::setfill('0') << static_cast<int>(header.getFlags())
          << std::dec << " win=" << header.getWindowSize() << " len=" << packet.getData().size()
          << " mss=" << (mss ? std::to_string(*mss) : "-") << std::endl;
  if (!logFile) logError = true;
}

std::string TCPConnectionManager::addressToString(std::uint32_t address) {
  in_addr ip {};
  ip.s_addr = htonl(address);
  char text[INET_ADDRSTRLEN];
  inet_ntop(AF_INET, &ip, text, sizeof(text));
  return text;
}

std::optional<std::uint32_t> TCPConnectionManager::localAddressFor(std::uint32_t remoteAddress) {
  int fd = socket(AF_INET, SOCK_DGRAM, 0);
  if (fd < 0) return std::nullopt;

  sockaddr_in remote {};
  remote.sin_family = AF_INET;
  remote.sin_port = htons(9);
  remote.sin_addr.s_addr = htonl(remoteAddress);

  sockaddr_in local {};
  socklen_t length = sizeof(local);
  bool ok = ::connect(fd, reinterpret_cast<sockaddr *>(&remote), sizeof(remote)) == 0 &&
            getsockname(fd, reinterpret_cast<sockaddr *>(&local), &length) == 0;
  ::close(fd);

  if (!ok) return std::nullopt;
  return ntohl(local.sin_addr.s_addr);
}

int TCPConnectionManager::msUntilTimeout(Clock::time_point deadline) {
  auto now = Clock::now();
  if (deadline <= now) return 0;
  auto duration = std::chrono::ceil<std::chrono::milliseconds>(deadline - now);
  return static_cast<int>(duration.count());
} 

void TCPConnectionManager::step(std::optional<Clock::time_point> deadline) {
  std::optional<Clock::time_point> wakeAt = nextTimer();
  if (deadline && (!wakeAt || *deadline < *wakeAt)) wakeAt = deadline;

  int timeout = wakeAt ? msUntilTimeout(*wakeAt) : -1;
  std::optional<IPv4Packet> ipPacket = ipv4.receive(timeout);
  if (ipPacket) dispatch(*ipPacket);

  checkTimers();
}

void TCPConnectionManager::dispatch(const IPv4Packet &ipPacket) {
  std::optional<TCPPacket> tcpPacket = IPToTCPPacket(ipPacket);
  if (!tcpPacket) return;

  const IPv4Header &ipHeader = ipPacket.header;
  const TCPHeader &tcpHeader = tcpPacket->getHeader();
  ConnectionTuple tuple(ipHeader.getDestinationAddress(), tcpHeader.getDestinationPort(),
                        ipHeader.getSourceAddress(), tcpHeader.getSourcePort());

  int fd = getFdForConnection(tuple);

  if (fd < 0 && tcpHeader.hasFlag(SYN) && !tcpHeader.hasFlag(ACK) &&
      listeningPorts.count(tuple.getLocalPort()) > 0) {
    fd = addConnection(tuple, State::SYN_RCVD);
  }

  if (fd < 0) return;

  logSegment("RECV", ipHeader.getSourceAddress(), ipHeader.getDestinationAddress(), ipHeader.getTtl(),
             ipHeader.getId(), *tcpPacket);
  handleSegment(*getConnectionForFd(fd), *tcpPacket);
}

void TCPConnectionManager::handleSegment(TCPConnection &connection, const TCPPacket &packet) {
  const TCPHeader &header = packet.getHeader();
  
  if (header.hasFlag(RST)) {
    connection.state = State::CLOSED;
    return;
  }

  connection.previousPeerWindow = connection.peerWindow;
  connection.peerWindow = header.getWindowSize();

  switch (connection.state) {
    case State::SYN_SENT:
      handleSynSent(connection, packet);
      break;
    case State::SYN_RCVD:
      handleSynRecv(connection, packet);
      break;
    case State::ESTABLISHED:
    case State::CLOSE_WAIT:
    case State::FIN_WAIT_1:
    case State::FIN_WAIT_2:
    case State::LAST_ACK:
      handleConnected(connection, packet);
      break;
    default:
      break;
  }
}

std::optional<TCPConnectionManager::Clock::time_point> TCPConnectionManager::nextTimer() const {
  std::optional<Clock::time_point> earliest;

  for (const auto &[fd, connection] : fdToConnection) {
    if (connection.state == State::CLOSED) continue;

    if (connection.retransmitAt && (!earliest || *connection.retransmitAt < *earliest)) {
      earliest = connection.retransmitAt;
    }
    if (connection.giveUpAt && (!earliest || *connection.giveUpAt < *earliest)) {
      earliest = connection.giveUpAt;
    }
  }
  return earliest;
}

void TCPConnectionManager::checkTimers() {
  auto now = Clock::now();

  for (auto &[fd, connection] : fdToConnection) {
    if (connection.state == State::CLOSED) continue;

    if (connection.giveUpAt && now >= *connection.giveUpAt) {
      connection.state = State::CLOSED;
      connection.timedOut = true;
      connection.retransmitAt.reset();
      connection.giveUpAt.reset();
      continue;
    }

    if (connection.retransmitAt && now >= *connection.retransmitAt) {
      onRetransmitTimeout(connection);
      connection.retransmitAt = now + retransmitTimeout(connection);
    }
  }
}

TCPConnectionManager::Clock::duration TCPConnectionManager::retransmitTimeout(const TCPConnection &connection) {
  if (connection.state == State::ESTABLISHED || connection.state == State::CLOSE_WAIT) {
    return connection.timeoutInterval;
  }
  return RETRANSMIT_TIMEOUT;
}

void TCPConnectionManager::updateRtt(TCPConnection &connection, std::uint32_t ackNumber) {
  if (connection.timedAck && static_cast<std::int32_t>(ackNumber - *connection.timedAck) >= 0) {
    Clock::duration sample = Clock::now() - connection.timedSentAt;
    connection.timedAck.reset();

    if (!connection.estimatedRtt) {
      connection.estimatedRtt = sample;
      connection.devRtt = sample / 2;
    } else {
      connection.devRtt = (3 * connection.devRtt + std::chrono::abs(sample - *connection.estimatedRtt)) / 4;
      connection.estimatedRtt = (7 * *connection.estimatedRtt + sample) / 8;
    }

    connection.timeoutInterval = std::clamp<Clock::duration>(*connection.estimatedRtt + 4 * connection.devRtt,
                                                             MIN_DATA_TIMEOUT, RETRANSMIT_TIMEOUT);
  }
}

void TCPConnectionManager::onRetransmitTimeout(TCPConnection &connection) {
  switch (connection.state) {
    case State::SYN_SENT:
      sendFlags(connection, SYN, true);
      break;
    case State::SYN_RCVD:
      sendFlags(connection, SYN | ACK, true);
      break;
    case State::FIN_WAIT_1:
    case State::LAST_ACK:
      sendFlags(connection, FIN | ACK, false);
      break;
    case State::ESTABLISHED:
    case State::CLOSE_WAIT:
      if (connection.sendBuffer.bytesOnRoute() > 0) {
        onCongestionTimeout(connection);
        connection.timeoutInterval = std::min<Clock::duration>(2 * connection.timeoutInterval, RETRANSMIT_TIMEOUT);
        connection.timedAck.reset();
        connection.sendBuffer.rewind();
        sendData(connection);
      }
      break;
    default:
      break;
  }
}

std::optional<TCPPacket> TCPConnectionManager::IPToTCPPacket(const IPv4Packet &packet) {
  TCPPacket tcpPacket;
  if (!tcpPacket.fromBuffer(packet.header.getSourceAddress(), packet.header.getDestinationAddress(),
                            packet.data.data(), packet.data.size())) {
    return std::nullopt;
  }
  return tcpPacket;
}

void TCPConnectionManager::sendFlags(TCPConnection &connection, std::uint8_t flags, bool mss) {
  TCPPacket packet;
  TCPHeader &header = packet.getHeader();

  header.setSeqNumber((flags & SYN) ? connection.isn : connection.sendBuffer.getSeqNum(flags & FIN));
  header.setAckNumber((flags & ACK) ? connection.recvBuffer.getRecvNext() : 0);
  header.setFlags(flags);
  header.setWindowSize(RECEIVE_WINDOW);

  if (mss) {
    header.setMss(OUR_MSS);
  }
  sendPacket(connection, packet);
}

void TCPConnectionManager::handleSynSent(TCPConnection &connection, const TCPPacket &packet) {
  const TCPHeader &header = packet.getHeader();

  if (!header.hasFlag(SYN) || !header.hasFlag(ACK)) return;
  if (header.getAckNumber() != connection.isn + 1) return;

  connection.sendBuffer.start(connection.isn + 1);
  connection.recvBuffer.start(header.getSeqNumber() + 1);
  connection.peerMSS = std::min<std::uint16_t>(OUR_MSS, header.getMss().value_or(DEFAULT_MSS));
  startCongestionControl(connection);

  sendFlags(connection, ACK, false);
  connection.state = State::ESTABLISHED;
  connection.retransmitAt.reset();
  connection.giveUpAt.reset();
}

int TCPConnectionManager::connect(std::uint32_t remoteAddress, std::uint16_t remotePort) {
  std::optional<std::uint32_t> localAddress = localAddressFor(remoteAddress);
  if (!localAddress) return -1;

  std::uniform_int_distribution<std::uint16_t> portRange(CLIENT_PORT_MIN, CLIENT_PORT_MAX);

  ConnectionTuple tuple = ConnectionTuple(*localAddress, portRange(randomiser), remoteAddress, remotePort);

  while (connectionToFd.find(tuple) != connectionToFd.end()) {
    tuple = ConnectionTuple(*localAddress, portRange(randomiser), remoteAddress, remotePort);
  }

  int fd = addConnection(tuple, State::SYN_SENT);
  TCPConnection *connection = getConnectionForFd(fd);

  connection->isn = randomiser();
  connection->accepted = true;
  sendFlags(*connection, SYN, true);

  connection->retransmitAt = Clock::now() + RETRANSMIT_TIMEOUT;
  connection->giveUpAt = Clock::now() + HANDSHAKE_TIMEOUT;

  while (connection->state == State::SYN_SENT) {
    step(std::nullopt);
  }

  if (connection->state != State::ESTABLISHED) {
    removeConnection(tuple);
    return -1;
  }

  return fd;
}

void TCPConnectionManager::handleSynRecv(TCPConnection &connection, const TCPPacket &packet) {
  const TCPHeader &header = packet.getHeader();

  if (header.hasFlag(SYN) && !header.hasFlag(ACK)) {
    if (!connection.synAckSent) {
      connection.isn = randomiser();
      connection.recvBuffer.start(header.getSeqNumber() + 1);
      connection.peerMSS = std::min(OUR_MSS, header.getMss().value_or(DEFAULT_MSS));
      connection.synAckSent = true;
      connection.giveUpAt = Clock::now() + HANDSHAKE_TIMEOUT;
    }
    sendFlags(connection, SYN | ACK, true);
    connection.retransmitAt = Clock::now() + RETRANSMIT_TIMEOUT;
    return;
  }

  if (header.hasFlag(ACK) && header.getAckNumber() == connection.isn + 1) {
    connection.sendBuffer.start(connection.isn + 1);
    startCongestionControl(connection);
    connection.state = State::ESTABLISHED;
    connection.retransmitAt.reset();
    connection.giveUpAt.reset();

    if (!packet.getData().empty() || header.hasFlag(FIN)) handleConnected(connection, packet);
  }
}

void TCPConnectionManager::listen(std::uint16_t localPort) {
  listeningPorts.insert(localPort);
}

void TCPConnectionManager::unlisten(std::uint16_t localPort) {
  listeningPorts.erase(localPort);

  std::vector<ConnectionTuple> pending;
  for (const auto &[fd, connection] : fdToConnection) {
    if (!connection.accepted && connection.tuple.getLocalPort() == localPort) {
      pending.push_back(connection.tuple);
    }
  }
  for (const ConnectionTuple &tuple : pending) removeConnection(tuple);
}

int TCPConnectionManager::accept(std::uint16_t localPort, int timeoutMs) {
  bool forever = timeoutMs < 0;
  auto giveUpAt = Clock::now() + std::chrono::milliseconds(forever ? 0 : timeoutMs);

  while (true) {
    std::vector<ConnectionTuple> failed;
    for (const auto &[fd, connection] : fdToConnection) {
      if (!connection.accepted && connection.state == State::CLOSED &&
          listeningPorts.count(connection.tuple.getLocalPort()) > 0) {
        failed.push_back(connection.tuple);
      }
    }
    for (const ConnectionTuple &tuple : failed) removeConnection(tuple);

    for (auto &[fd, connection] : fdToConnection) {
      if (!connection.accepted &&
          (connection.state == State::ESTABLISHED || connection.state == State::CLOSE_WAIT) &&
          connection.tuple.getLocalPort() == localPort) {
        connection.accepted = true;
        return fd;
      }
    }

    if (!forever && Clock::now() >= giveUpAt) return -1;
    if (forever) step(std::nullopt);
    else step(giveUpAt);
  }
}

void TCPConnectionManager::handleConnected(TCPConnection &connection, const TCPPacket &packet) {
  const TCPHeader &header = packet.getHeader();
  if (header.hasFlag(SYN) && header.hasFlag(ACK) && header.getAckNumber() == connection.isn + 1) {
    sendFlags(connection, ACK, false);
    return;
  }

  if (header.hasFlag(ACK) && !header.hasFlag(SYN)) {
    std::uint32_t unAckedBefore = connection.sendBuffer.getSentUnAcked();
    bool progressed = connection.sendBuffer.acknowledge(header.getAckNumber());
    bool sending = connection.state == State::ESTABLISHED || connection.state == State::CLOSE_WAIT;

    bool duplicate = !progressed && sending && packet.getData().empty() && !header.hasFlag(FIN) &&
                     header.getAckNumber() == connection.sendBuffer.getSentUnAcked() &&
                     connection.sendBuffer.bytesOnRoute() > 0 && !connection.sendBuffer.isResending() &&
                     header.getWindowSize() == connection.previousPeerWindow;

    if (duplicate) onDuplicateAck(connection);

    if (progressed && sending) {
      updateRtt(connection, header.getAckNumber());
      onNewAck(connection, header.getAckNumber(), header.getAckNumber() - unAckedBefore);
      connection.retransmitAt.reset();
      connection.giveUpAt = Clock::now() + SEND_TIMEOUT;
      sendData(connection);

      if (connection.sendBuffer.bytesOnRoute() > 0) {
        connection.retransmitAt = Clock::now() + connection.timeoutInterval;
      } else if (!connection.sendBuffer.hasUnsent()) {
        connection.giveUpAt.reset();
      }
    }
  }

  bool needsAck = false;

  if (!packet.getData().empty()) {  
    connection.recvBuffer.append(header.getSeqNumber(), packet.getData());
    needsAck = true;
  }

  if (header.hasFlag(FIN)) {
    connection.recvBuffer.setFin(header.getSeqNumber() + static_cast<std::uint32_t>(packet.getData().size()));
    needsAck = true;
  }

  if (needsAck) sendFlags(connection, ACK, false);

  bool sentFinAcked = connection.sendBuffer.getFinAcked();
  bool peerFinIn = connection.recvBuffer.finReached();

  switch(connection.state) {
    case State::ESTABLISHED: {
      if (peerFinIn) connection.state = State::CLOSE_WAIT;
      break;
    }
    case State::FIN_WAIT_1: {
      if (sentFinAcked && peerFinIn) connection.state = State::CLOSED;
      else if (sentFinAcked) connection.state = State::FIN_WAIT_2;
      break;
    }
    case State::FIN_WAIT_2: {
      if (peerFinIn) connection.state = State::CLOSED;
      break;
    }
    case State::LAST_ACK: {
      if (sentFinAcked) connection.state = State::CLOSED;
      break;
    }
    default:
      break;
  }

  if (connection.state == State::CLOSED) {
    connection.giveUpAt.reset();
    connection.retransmitAt.reset();
  }
}

std::vector<std::uint8_t> TCPConnectionManager::recv(int fd, int timeoutMs) {
  TCPConnection *connection = getConnectionForFd(fd);
  if (!connection) return {};

  bool forever = timeoutMs < 0;
  auto deadline = Clock::now() + std::chrono::milliseconds(forever ? 0 : timeoutMs);

  while (true) {
    if (connection->recvBuffer.isFinished()) return {};
    if (connection->recvBuffer.hasData()) return connection->recvBuffer.read(65536);
    if (connection->state == State::CLOSED) return {};
    if (!forever && Clock::now() >= deadline) return {};

    if (forever) step(std::nullopt);
    else step(deadline);
  }
}

bool TCPConnectionManager::isEndOfStream(int fd) {
  TCPConnection *connection = getConnectionForFd(fd);
  if (!connection) return false;
  return connection->recvBuffer.isFinished();
}

bool TCPConnectionManager::isClosed(int fd) {
  TCPConnection *connection = getConnectionForFd(fd);
  return !connection || connection->state == State::CLOSED;
}

void TCPConnectionManager::close(int fd) {
  TCPConnection *connection = getConnectionForFd(fd);
  if (!connection) return;

  while ((connection->state == State::ESTABLISHED || connection->state == State::CLOSE_WAIT) &&
         (connection->sendBuffer.hasUnsent() || connection->sendBuffer.bytesOnRoute() > 0)) {
    step(std::nullopt);
  }

  if (connection->state == State::ESTABLISHED || connection->state == State::CLOSE_WAIT) {
    sendFlags(*connection, FIN | ACK, false);
    connection->sendBuffer.markFinSent();
    if (connection->state == State::ESTABLISHED) connection->state = State::FIN_WAIT_1;
    else connection->state = State::LAST_ACK;
    
    connection->retransmitAt = Clock::now() + RETRANSMIT_TIMEOUT;
    connection->giveUpAt = Clock::now() + std::chrono::seconds(2);

    while (connection->state != State::CLOSED) step(std::nullopt);
  }
  removeConnection(connection->tuple);
}

void TCPConnectionManager::sendDataSegment(TCPConnection &connection, std::uint32_t seq, std::vector<std::uint8_t> payload) {
  TCPPacket packet;
  TCPHeader &header = packet.getHeader();

  header.setSeqNumber(seq);
  header.setAckNumber(connection.recvBuffer.getRecvNext());
  header.setFlags(ACK | PSH);
  header.setWindowSize(RECEIVE_WINDOW);
  packet.setData(std::move(payload));

  sendPacket(connection, packet);
}

void TCPConnectionManager::sendData(TCPConnection &connection) {
  while (true) {
    std::size_t window = std::min<std::size_t>(connection.cwnd, connection.peerWindow);
    std::size_t inFlight = connection.sendBuffer.bytesOnRoute();
    if (inFlight >= window) break;

    std::size_t room = window - inFlight;
    std::size_t segment = std::min<std::size_t>(connection.peerMSS, connection.sendBuffer.unsentBytes());
    if (segment == 0) break;
    if (room < segment && inFlight > 0) break;

    std::uint32_t seq = connection.sendBuffer.getSendNext();
    bool newData = !connection.sendBuffer.isResending();
    std::vector<std::uint8_t> payload = connection.sendBuffer.nextSegment(std::min(segment, room));

    if (newData && !connection.timedAck) {
      connection.timedAck = seq + static_cast<std::uint32_t>(payload.size());
      connection.timedSentAt = Clock::now();
    }

    sendDataSegment(connection, seq, std::move(payload));
    if (!connection.retransmitAt) connection.retransmitAt = Clock::now() + connection.timeoutInterval;
  }
}

ssize_t TCPConnectionManager::send(int fd, const std::uint8_t *data, std::size_t length) {
  TCPConnection *connection = getConnectionForFd(fd);
  if (!connection) return -1;
  if (connection->state != State::ESTABLISHED && connection->state != State::CLOSE_WAIT) return -1;
  if (length == 0) return 0;

  if (!connection->giveUpAt) connection->giveUpAt = Clock::now() + SEND_TIMEOUT;

  std::size_t offset = 0;
  while (true) {
    offset += connection->sendBuffer.append(data + offset, length - offset);
    sendData(*connection);

    if (offset == length) return static_cast<ssize_t>(length);
    if (connection->state == State::CLOSED) return -1;

    step(std::nullopt);
  }
}

void TCPConnectionManager::startCongestionControl(TCPConnection &connection) {
  connection.cwnd = INITIAL_CWND_SEGMENTS * connection.peerMSS;
  connection.ssthresh = RECEIVE_WINDOW;
  connection.dupAckCount = 0;
  connection.inFastRecovery = false;
}

void TCPConnectionManager::onNewAck(TCPConnection &connection, std::uint32_t ackNumber, std::uint32_t bytesAcked) {
  std::uint32_t mss = connection.peerMSS;
  connection.dupAckCount = 0;

  if (connection.inFastRecovery && static_cast<std::int32_t>(ackNumber - connection.recoverySeq) < 0) {
    sendDataSegment(connection, connection.sendBuffer.getSentUnAcked(), connection.sendBuffer.resendSegment(mss));
    connection.timedAck.reset();
    connection.cwnd -= std::min(connection.cwnd, bytesAcked);
    connection.cwnd += mss;
  } else if (connection.inFastRecovery) {
    connection.cwnd = connection.ssthresh;
    connection.inFastRecovery = false;
  } else if (connection.cwnd < connection.ssthresh) {
    connection.cwnd += mss;
  } else {
    connection.cwnd += std::max<std::uint32_t>(1, mss * mss / connection.cwnd);
  }
}

void TCPConnectionManager::onDuplicateAck(TCPConnection &connection) {
  std::uint32_t mss = connection.peerMSS;
  connection.dupAckCount++;

  if (connection.inFastRecovery) {
    connection.cwnd += mss;
    sendData(connection);
  } else if (connection.dupAckCount == DUP_ACK_THRESHOLD) {
    std::uint32_t inFlight = static_cast<std::uint32_t>(connection.sendBuffer.bytesOnRoute());
    connection.ssthresh = std::max<std::uint32_t>(inFlight / 2, 2 * mss);
    sendDataSegment(connection, connection.sendBuffer.getSentUnAcked(),
                    connection.sendBuffer.resendSegment(mss));
    connection.cwnd = connection.ssthresh + DUP_ACK_THRESHOLD * mss;
    connection.inFastRecovery = true;
    connection.recoverySeq = connection.sendBuffer.getSendMax();
    connection.timedAck.reset();
    connection.retransmitAt = Clock::now() + connection.timeoutInterval;
  }
}

void TCPConnectionManager::onCongestionTimeout(TCPConnection &connection) {
  std::uint32_t mss = connection.peerMSS;
  std::uint32_t inFlight = static_cast<std::uint32_t>(connection.sendBuffer.bytesOnRoute());
  if (!connection.sendBuffer.isResending()) {
    connection.ssthresh = std::max<std::uint32_t>(inFlight / 2, 2 * mss);
  }
  connection.cwnd = mss;
  connection.dupAckCount = 0;
  connection.inFastRecovery = false;
}
