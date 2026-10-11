#ifndef LOWLAYER_H
#define LOWLAYER_H

int LOWstartServerFd(int port);
int LOWacceptClient(int listenFd);
int LOWcloseClient(int clientFd);
// >0: data readable (or peer closed), 0: timed out, <0: error
int LOWpollClient(int clientFd, int timeoutMs);
// bytes read, 0: peer closed, <0: error
int LOWrecvClient(int clientFd, char* buf, unsigned long len);
int LOWcloseServer(int listenFd);
int LOWsendClient(int clientFd, const char* buf, unsigned long len);
#endif