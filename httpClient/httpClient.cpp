#include "httpClient.h"
#include <iostream>
#include <algorithm>
#include <cstring>
#include <sstream>
#include <map>

#include <netdb.h>
#include <arpa/inet.h>
#include <unistd.h>

HttpClient::HttpClient(std::string url, std::string oFile, std::string lFile){
    port=80;
    path="/";
    this->url=url;
    socketFd=-1;
    this->outputFile=oFile;
    this->logFile=lFile;
}

HttpClient::~HttpClient(){}

int HttpClient::runClient(){
    parseUrl();
    resolveDNS();
    startTcp();
    sendReq();
    recvRes();
    closeTcp();

    return 0;
}

void HttpClient::parseUrl(){
    size_t httpEnd = url.find("://");
    std::string protocol = (httpEnd == std::string::npos) ? "" : url.substr(0, httpEnd);
    if(protocol!="http"){
        std::cerr<<"Invalid protocol: "<<protocol<<std::endl;
        return;
    }
    size_t hostnamePos = (httpEnd == std::string::npos) ? 0 : httpEnd + 3;

    size_t pathPos = std::min({url.find('/', hostnamePos), url.find('?', hostnamePos), url.find('#', hostnamePos)});

    if (pathPos != std::string::npos){
        hostNamePort = url.substr(hostnamePos, pathPos - hostnamePos);
        path = url.substr(pathPos);
    } 
    else{
        hostNamePort = url.substr(hostnamePos);
        path = "/";
    }

    size_t colonPos = hostNamePort.find(':');
    if (colonPos != std::string::npos){
        hostname = hostNamePort.substr(0, colonPos);
        std::string hostPort = hostNamePort.substr(colonPos + 1);
        try{
            port = stoi(hostNamePort.substr(colonPos + 1));
        }
        catch(...){
            std::cerr<<"Invalid port number in URL: "<<hostPort<<std::endl;
            return;
        }
        if(port < 1 || port > 65535){
            std::cerr<<"Port number out of range: "<<port<<std::endl;
            return;
        }
    } 
    else{
        hostname = hostNamePort;
        port = 80;
    }

    std::cerr<<"Hostname: "<<hostname<<std::endl;
    std::cerr<<"Port: "<<port<<std::endl;
    std::cerr<<"Path: "<<path<<std::endl;
}

void HttpClient::resolveDNS(){
    struct addrinfo config{};
    config.ai_family = AF_INET;
    config.ai_socktype = SOCK_STREAM;

    struct addrinfo* result=nullptr;
    
    int status =getaddrinfo(hostname.c_str(), std::to_string(port).c_str(), &config, &result);
    if (status != 0) {
        std::cerr << "getaddrinfo error: " << gai_strerror(status) << std::endl;
        freeaddrinfo(result);
        return;
    }
    std::cerr<<"IP Address: "<<inet_ntoa(((sockaddr_in*)result->ai_addr)->sin_addr)<<std::endl;
    ipAddrress = inet_ntoa(((sockaddr_in*)result->ai_addr)->sin_addr);
    freeaddrinfo(result);
}

void HttpClient::startTcp(){
    socketFd = socket(AF_INET, SOCK_STREAM, 0);
    if (socketFd < 0) {
        std::cerr << "Error creating socket" << std::endl;
        return;
    }

    struct sockaddr_in serverAddr{};
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_port = htons(port);
    inet_pton(AF_INET, ipAddrress.c_str(), &serverAddr.sin_addr);

    if (connect(socketFd, (struct sockaddr*)&serverAddr, sizeof(serverAddr)) < 0) {
        std::cerr << "Error connecting to server" << std::endl;
        close(socketFd);
        socketFd = -1;
        return;
    }
    std::cerr << "Connected to " << hostname<<", ipAddr: " << ipAddrress << " on port " << port << std::endl;
}

void HttpClient::sendReq(){
    std::string req = "GET " + path + " HTTP/1.1\r\nHost: " + hostNamePort + "\r\nConnection: close\r\n\r\n";
    ssize_t sent = 0;
    while(sent<req.size()){
        ssize_t bytesSent = send(socketFd, req.c_str(), req.size(), 0);
        if (bytesSent < 0) {
            std::cerr << "Error sending request" << std::endl;
            return;
        }
        sent += bytesSent;
    }
    std::cerr << "Request sent: " << sent << " bytes" << std::endl;
}

void HttpClient::recvRes(){
    char buffer[4096];
    bool read=true;
    std::ostringstream headerStream,bodySteam;
    ssize_t bytesRead;
    do {
        bytesRead = recv(socketFd, buffer, sizeof(buffer)-1, 0);
        if(bytesRead<0){
            std::cerr << "Error reading response" << std::endl;
            return;
        }
        buffer[bytesRead] = '\0';
        if (read) {
            headerStream.write(buffer, bytesRead);
        }
        else{
            bodySteam.write(buffer, bytesRead);
        }
        if(std::strstr(buffer, "\r\n\r\n")!=nullptr){
            read=false;
        }
    }
    while (bytesRead > 0);
    parseResHeaders(headerStream.str());
    std::cerr << "Response header received:\n" << headerStream.str() << std::endl;
    std::cerr << "Response body received:\n" << bodySteam.str() << std::endl;
}

std::string HttpClient::parseResHeaders(std::string headers){
    std::istringstream stream(headers);
    std::string line;
    std::string statusLine;
    std::map<std::string, std::string> headerMap;

    if (std::getline(stream, line)) {
        statusLine = line;
    }

    while (std::getline(stream, line)) {
        if (line.empty() || line == "\r") {
            break;
        }
        size_t colonPos = line.find(':');
        if (colonPos != std::string::npos) {
            std::string key = line.substr(0, colonPos);
            std::string value = line.substr(colonPos + 1);
            key.erase(key.find_last_not_of(" \t\r\n") + 1);
            value.erase(0, value.find_first_not_of(" \t\r\n"));
            headerMap[key] = value;
        }
    }
    std::cerr<<"Status Line:::: "<<statusLine<<std::endl;
    for(auto i:headerMap){
        std::cerr<<i.first<<" :::: "<<i.second<<std::endl;
    }
    return "hehe";
}

void HttpClient::closeTcp(){
    if (socketFd >= 0) {
        close(socketFd);
        socketFd = -1;
        std::cerr << "Socket closed" << std::endl;
    }
}