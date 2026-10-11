#include "lowLayer.h"

#include <cstring>
#include <iostream>

#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <poll.h>
#include <cerrno>

int LOWcloseServer(int listenFd){
    if(listenFd<0) return 0;
    if(close(listenFd)<0){
        std::cerr<<"close: "<<strerror(errno)<<std::endl;
        return 1;
    }
    std::cerr<<"Closed server socket "<<listenFd<<std::endl;
    return 0;
}

int LOWstartServerFd(int port){
    int listenFd=socket(AF_INET, SOCK_STREAM, 0);
    if(listenFd<0){
        std::cerr<<"socket: "<<strerror(errno)<<std::endl;
        return -1;
    }

    int on=1;
    setsockopt(listenFd, SOL_SOCKET, SO_REUSEADDR, &on, sizeof(on));

    sockaddr_in addr{};
    addr.sin_family=AF_INET;
    addr.sin_addr.s_addr=htonl(INADDR_ANY);
    addr.sin_port=htons(port);
    if(bind(listenFd, (sockaddr*)&addr, sizeof(addr))<0){
        std::cerr<<"bind: "<<strerror(errno)<<std::endl;
        close(listenFd);
        return -1;
    }
    if(listen(listenFd, 16)<0){
        std::cerr<<"listen: "<<strerror(errno)<<std::endl;
        close(listenFd);
        return -1;
    }
    std::cerr<<"Listening on port "<<port<<std::endl;
    return listenFd;
}

int LOWacceptClient(int listenFd){
    sockaddr_in peer{};
    socklen_t peerLen=sizeof(peer);
    int clientFd=accept(listenFd, (sockaddr*)&peer, &peerLen);
    if(clientFd<0){
        std::cerr<<"accept: "<<strerror(errno)<<std::endl;
        return -1;
    }
    std::cerr<<"Accepted connection from "<<inet_ntoa(peer.sin_addr)<<":"<<ntohs(peer.sin_port)<<std::endl;
    return clientFd;
}

int LOWcloseClient(int clientFd){
    if(clientFd<0) return 0;
    if(close(clientFd)<0){
        std::cerr<<"close: "<<strerror(errno)<<std::endl;
        return 1;
    }
    return 0;
}

int LOWpollClient(int clientFd, int timeoutMs){
    pollfd pfd{};
    pfd.fd=clientFd;
    pfd.events=POLLIN;
    int r;
    do{
        r=poll(&pfd, 1, timeoutMs);
    }
    while(r<0 && errno==EINTR);
    if(r<0) std::cerr<<"poll: "<<strerror(errno)<<std::endl;
    return r;
}

int LOWrecvClient(int clientFd, char* buf, unsigned long len){
    int n;
    do{
        n=recv(clientFd, buf, len, 0);
    }
    while(n<0 && errno==EINTR);
    if(n<0) std::cerr<<"recv: "<<strerror(errno)<<std::endl;
    return n;
}

// bytes sent (may be fewer than len), <0: error
int LOWsendClient(int clientFd, const char* buf, unsigned long len){
    int n;
    do{
        n=send(clientFd, buf, len, MSG_NOSIGNAL);
    }
    while(n<0 && errno==EINTR);
    if(n<0) std::cerr<<"send: "<<strerror(errno)<<std::endl;
    return n;
}