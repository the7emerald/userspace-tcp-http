#include "httpClient.h"
#include <iostream>
#include <fstream>
#include <algorithm>
#include <cstring>
#include <sstream>
#include <cctype>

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
    int err;

    if((err=parseUrl())==2) return err;
    if((err=resolveDNS())==2) return err;
    if((err=startTcp())==2) return err;
    if((err=sendReq())==2) return err;
    if((err=recvRes())==2) return err;
    if((err=writeBodyToFile())==2) return err;
    parseStatusLine();
    int exitCode;
    if(resHeader.statusCode>=200 && resHeader.statusCode<300) exitCode=0;
    else exitCode=1;
    closeTcp();
    return exitCode;
}

int HttpClient::parseUrl(){
    size_t httpEnd = url.find("://");
    std::string protocol = (httpEnd == std::string::npos) ? "" : url.substr(0, httpEnd);
    if(protocol!="http"){
        std::cerr<<"Invalid protocol: "<<protocol<<std::endl;
        return 2;
    }

    size_t hostnameStartPos = (httpEnd == std::string::npos) ? 0 : httpEnd + 3;
    size_t pathStartPos = std::min({url.find('/', hostnameStartPos), url.find('?', hostnameStartPos), url.find('#', hostnameStartPos)});

    if (pathStartPos != std::string::npos){
        hostnameAndPort = url.substr(hostnameStartPos, pathStartPos - hostnameStartPos);
        path = url.substr(pathStartPos);
    } 
    else{
        hostnameAndPort = url.substr(hostnameStartPos);
        path = "/";
    }

    size_t colonPos = hostnameAndPort.find(':');
    if (colonPos != std::string::npos){
        hostname = hostnameAndPort.substr(0, colonPos);
        std::string hostPort = hostnameAndPort.substr(colonPos + 1);
        try{
            port = stoi(hostnameAndPort.substr(colonPos + 1));
        }
        catch(...){
            std::cerr<<"Invalid port number in URL: "<<hostPort<<std::endl;
            return 2;
        }
        if(port < 1 || port > 65535){
            std::cerr<<"Port number out of range: "<<port<<std::endl;
            return 2;
        }
    } 
    else{
        hostname = hostnameAndPort;
        port = 80;
    }

    std::cerr<<"Hostname: "<<hostname<<std::endl;
    std::cerr<<"Port: "<<port<<std::endl;
    std::cerr<<"Path: "<<path<<std::endl;
    return 0;
}

int HttpClient::resolveDNS(){
    struct addrinfo config{};
    config.ai_family = AF_INET;
    config.ai_socktype = SOCK_STREAM;

    struct addrinfo* result=nullptr;
    
    int status =getaddrinfo(hostname.c_str(), std::to_string(port).c_str(), &config, &result);
    if (status != 0) {
        std::cerr << "getaddrinfo error: " << gai_strerror(status) << std::endl;
        freeaddrinfo(result);
        return 2;
    }
    std::cerr<<"IP Address: "<<inet_ntoa(((sockaddr_in*)result->ai_addr)->sin_addr)<<std::endl;
    ipAddrress = inet_ntoa(((sockaddr_in*)result->ai_addr)->sin_addr);
    freeaddrinfo(result);
    return 0;
}

int HttpClient::startTcp(){
    socketFd = socket(AF_INET, SOCK_STREAM, 0);
    if (socketFd < 0) {
        std::cerr << "Error creating socket" << std::endl;
        return 2;
    }

    struct sockaddr_in serverAddr{};
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_port = htons(port);
    inet_pton(AF_INET, ipAddrress.c_str(), &serverAddr.sin_addr);

    if (connect(socketFd, (struct sockaddr*)&serverAddr, sizeof(serverAddr)) < 0) {
        std::cerr << "Error connecting to server" << std::endl;
        close(socketFd);
        socketFd = -1;
        return 2;
    }
    std::cerr << "Connected to " << hostname<<", ipAddr: " << ipAddrress << " on port " << port << std::endl;
    return 0;
}

int HttpClient::sendReq(){
    std::string req = "GET " + path + " HTTP/1.1\r\nHost: " + hostnameAndPort + "\r\nConnection: close\r\n\r\n";
    ssize_t sent = 0;
    while(sent<req.size()){
        ssize_t bytesSent = send(socketFd, req.c_str(), req.size(), 0);
        if (bytesSent < 0) {
            std::cerr << "Error sending request" << std::endl;
            return 2;
        }
        sent += bytesSent;
    }
    std::cerr << "Request sent: " << sent << " bytes" << std::endl;
    return 0;
}

int HttpClient::recvRes(){
    char buffer[4096];

    bool headerFinished=false;
    std::ostringstream headerStream,bodySteam;

    ssize_t recvedBytes;

    do {
        recvedBytes = recv(socketFd, buffer, sizeof(buffer)-1, 0);
        if(recvedBytes<0){
            std::cerr << "Error reading response" << std::endl;
            return 2;
        }
        buffer[recvedBytes] = '\0';

        if (!headerFinished) {
            if(std::strstr(buffer, "\r\n\r\n")!=nullptr){
                ssize_t bytesToHeaderEnd = std::strstr(buffer, "\r\n\r\n") - buffer + 4;
                headerStream.write(buffer, bytesToHeaderEnd);
                
                headerFinished=true;
                parseResHeaders(headerStream.str());

                bodySteam.write(buffer + bytesToHeaderEnd, recvedBytes - bytesToHeaderEnd);
                parseResBody(&bodySteam, recvedBytes - bytesToHeaderEnd);
                if(resBody.complete) break;
                continue;
            }
            headerStream.write(buffer, recvedBytes);
        }
        else{
            bodySteam.write(buffer, recvedBytes);
            parseResBody(&bodySteam, recvedBytes);
            if(resBody.complete) break;
        }
    }
    while (recvedBytes > 0);

    std::cerr << "Response header received:\n" << headerStream.str() << std::endl;
    std::cerr << "Response body received:\n" << bodySteam.str() << std::endl;
    return 0;
}

void HttpClient::parseResBody(std::ostringstream* bodyStream, ssize_t recvedBytes){
    if(resHeader.isChunked){
        return parseChunkedBody(bodyStream, recvedBytes);
    }
    else return parseContentLengthBody(bodyStream, recvedBytes);
}

void HttpClient::parseContentLengthBody(std::ostringstream* bodyStream, ssize_t recvedBytes){
    resBody.length += recvedBytes;
    resBody.complete = (resHeader.contentLength <= resBody.length);
    if(resBody.complete) {
        resBody.body = bodyStream->str().substr(0, resHeader.contentLength);
        std::cerr<<"Content-Length Body Length: "<<resBody.length<<std::endl;
        std::cerr<<"Content-Length Body Complete: "<<resBody.complete<<std::endl;
    }
    else std::cerr<<"chha"<<std::endl;
}

void HttpClient::parseChunkedBody(std::ostringstream* bodyStream, ssize_t recvedBytes){
    std::string body = bodyStream->str();
    size_t pos = 0;
    resBody.body.clear();
    resBody.length = 0;

    while (pos < body.size()) {
        size_t chunkSizeEnd = body.find("\r\n", pos);
        if (chunkSizeEnd == std::string::npos) {
            break;
        }

        std::string chunkSizeStr = body.substr(pos, chunkSizeEnd - pos);
        size_t chunkSize;
        try {
            chunkSize = std::stoul(chunkSizeStr, nullptr, 16);
        } catch (...) {
            std::cerr << "Invalid chunk size: " << chunkSizeStr << std::endl;
            return;
        }

        if (chunkSize == 0) {
            resBody.complete = true;
            break;
        }

        pos = chunkSizeEnd + 2; // Move past the "\r\n"
        if (pos + chunkSize > body.size()) {
            break; // Not enough data for the chunk
        }

        resBody.body.append(body.substr(pos, chunkSize));
        resBody.length += chunkSize;
        pos += chunkSize + 2; // Move past the chunk and its trailing "\r\n"
    }

    std::cerr << "Chunked Body Length: " << resBody.length << std::endl;
    std::cerr << "Chunked Body Complete: " << resBody.complete << std::endl;
    return;
}

void HttpClient::parseResHeaders(std::string headers){
    std::istringstream stream(headers);
        
    std::string line;
    if (std::getline(stream, line)) {
        resHeader.statusLine = line;
    }

    while (std::getline(stream, line)) {
        if (line.empty() || line == "\r") {
            break;
        }
        size_t colonPos = line.find(':');
        if (colonPos != std::string::npos) {
            std::string key = line.substr(0, colonPos);
            std::string value = line.substr(colonPos + 1);

            std::transform(key.begin(), key.end(), key.begin(), [](unsigned char c) {
                return std::tolower(c);
            });

            std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) {
                return std::tolower(c);
            });

            if(key=="content-length"){
                resHeader.contentLength=std::stoi(value);
            }
            else if(key=="transfer-encoding"){
                resHeader.isChunked=value.find("chunked")!=std::string::npos;
            }
        }
    }
    std::cerr<<"Status Line:::: "<<resHeader.statusLine<<std::endl;
    std::cerr<<"Content Length:::: "<<resHeader.contentLength<<std::endl;
    std::cerr<<"Is Chunked:::: "<<resHeader.isChunked<<std::endl;
}

int HttpClient::writeBodyToFile(){
    if(outputFile.empty()){
        std::cout.write(resBody.body.c_str(), resBody.length);
        return 0;
    }
    std::ofstream outFile(outputFile, std::ios::binary);
    if (!outFile) {
        std::cerr << "Error opening output file: " << outputFile << std::endl;
        return 2;
    }
    outFile.write(resBody.body.c_str(), resBody.length);
    outFile.close();
    std::cerr << "Response body written to file: " << outputFile << std::endl;
    return 0;
}

void HttpClient::parseStatusLine(){
    std::istringstream stream(resHeader.statusLine);
    std::string version, status, reason;
    if (std::getline(stream, version, ' ') && std::getline(stream, status, ' ') && std::getline(stream, reason)) {
        resHeader.statusCode = std::stoi(status);
    }
}

int HttpClient::closeTcp(){
    if (socketFd >= 0) {
        close(socketFd);
        socketFd = -1;
        std::cerr << "Socket closed" << std::endl;
    }
    return 0;
}