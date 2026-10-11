#include <algorithm>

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

  return ipv4.send(sendParams);
}

int TCPConnectionManager::msUntilTimeout(Clock::time_point deadline) {
  auto now = Clock::now();
  if (deadline <= now) return 0;
  auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - now);
  return static_cast<int>(duration.count());
} 

void TCPConnectionManager::step(std::optional<Clock::time_point> deadline) {
  int timeout = deadline ? msUntilTimeout(*deadline) : -1;
  std::optional<IPv4Packet> ipPacket = ipv4.receive(timeout);
  if (!ipPacket) return;

  std::optional<TCPPacket> tcpPacket = IPToTCPPacket(*ipPacket);
  if (!tcpPacket) return;

  const IPv4Header &ipHeader = ipPacket->header;
  const TCPHeader &tcpHeader = tcpPacket->getHeader();
  ConnectionTuple tuple(ipHeader.getDestinationAddress(), tcpHeader.getDestinationPort(),
                        ipHeader.getSourceAddress(), tcpHeader.getSourcePort());

  int fd = getFdForConnection(tuple);

  if (fd < 0 && tcpHeader.hasFlag(SYN) && !tcpHeader.hasFlag(ACK) &&
      listeningPorts.count(tuple.getLocalPort()) > 0) {
    fd = addConnection(tuple, State::SYN_RCVD);
  }

  if (fd < 0) return;

  handleSegment(*getConnectionForFd(fd), *tcpPacket);
}

void TCPConnectionManager::handleSegment(TCPConnection &connection, const TCPPacket &packet) {
  const TCPHeader &header = packet.getHeader();
  
  if (header.hasFlag(RST)) {
    connection.state = State::CLOSED;
    return;
  }

  connection.peerWindow = header.getWindowSize();

  switch (connection.state) {
    case State::SYN_SENT:
      handleSynSent(connection, packet);
      break;
    case State::SYN_RCVD:
      handleSynRecv(connection, packet);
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

  header.setSeqNumber((flags & SYN) ? connection.isn : connection.sendBuffer.getSendNext());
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

  sendFlags(connection, ACK, false);
  connection.state = State::ESTABLISHED;
}

int TCPConnectionManager::connect(std::uint32_t localAddress, std::uint32_t remoteAddress, std::uint16_t remotePort) {
  std::uniform_int_distribution<std::uint16_t> portRange(CLIENT_PORT_MIN, CLIENT_PORT_MAX);
 
  ConnectionTuple tuple = ConnectionTuple(localAddress, portRange(randomiser), remoteAddress, remotePort);

  while (connectionToFd.find(tuple) != connectionToFd.end()) {
    tuple = ConnectionTuple(localAddress, portRange(randomiser), remoteAddress, remotePort);
  }

  int fd = addConnection(tuple, State::SYN_SENT);
  TCPConnection *connection = getConnectionForFd(fd);

  connection->isn = randomiser();
  sendFlags(*connection, SYN, true);

  auto deadline = Clock::now() + std::chrono::seconds(6);
  auto retransmit = Clock::now() + std::chrono::seconds(1);

  while(connection->state == State::SYN_SENT && Clock::now() < deadline) {
    step(std::min(retransmit, deadline));
    
    if (connection->state == State::SYN_SENT && Clock::now() >= retransmit) {
      sendFlags(*connection, SYN, true);
      retransmit = Clock::now() + std::chrono::seconds(1);
    }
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
    }
    sendFlags(connection, SYN | ACK, true);
    return;
  }

  if (header.hasFlag(ACK) && header.getAckNumber() == connection.isn + 1) {
    connection.sendBuffer.start(connection.isn + 1);
    connection.state = State::ESTABLISHED;
  }
}

void TCPConnectionManager::listen(std::uint16_t localPort) {
  listeningPorts.insert(localPort);
}

int TCPConnectionManager::accept(std::uint16_t localPort, int timeoutMs) {
  bool forever = timeoutMs < 0;
  auto giveUpAt = Clock::now() + std::chrono::milliseconds(forever ? 0 : timeoutMs);

  while (true) {
    for (auto &[fd, connection] : fdToConnection) {
      if (!connection.accepted &&
          connection.state == State::ESTABLISHED &&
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