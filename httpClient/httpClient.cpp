#include "httpClient.h"

#include <iostream>
#include <algorithm>
#include <cstring>
#include <sstream>
#include <cctype>

#include <netdb.h>
#include <arpa/inet.h>

HttpClient::HttpClient(std::string url, std::string oFile, std::string lFile){
    port=80;
    path="/";
    this->url=url;
    this->outputFile=oFile;
    this->logFile=lFile;
    if(!logFile.empty()){
        logStream.open(logFile, std::ios::out | std::ios::trunc);
        if(!logStream) logFailed=true;
    }
}

HttpClient::~HttpClient(){ closeTcp(); }

void HttpClient::logMsg(const std::string& msg){
    if(!logStream.is_open()) return;
    logStream<<msg<<std::endl;
    if(!logStream) logFailed=true;
}

int HttpClient::accountLogErrors(int code){
    return logFailed ? 2 : code;
}

int HttpClient::runClient(){
    int err;

    if(logFailed){
        std::cerr<<"Cannot write to log file: "<<logFile<<std::endl;
        return 2;
    }
    if((err=accountLogErrors(parseUrl()))==2) return err;
    if((err=accountLogErrors(resolveDNS()))==2) return err;
    if((err=accountLogErrors(startTcp()))==2) return err;
    if((err=accountLogErrors(sendReq()))==2) return err;
    if((err=accountLogErrors(recvRes()))==2) return err;
    if((err=accountLogErrors(writeBodyToFile()))==2) return err;
    writeStatusLine();
    parseStatusLine();
    int exitCode;
    if(resHeader.statusCode>=200 && resHeader.statusCode<300) exitCode=0;
    else exitCode=1;
    closeTcp();
    return accountLogErrors(exitCode);
}

int HttpClient::parseUrl(){
    size_t httpEnd = url.find("://");
    std::string protocol = (httpEnd == std::string::npos) ? "" : url.substr(0, httpEnd);
    if(protocol!="http"){
        logMsg("Invalid protocol: "+protocol);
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
            logMsg("Invalid port number in URL: "+hostPort);
            return 2;
        }
        if(port < 1 || port > 65535){
            logMsg("Port number out of range: "+std::to_string(port));
            return 2;
        }
    } 
    else{
        hostname = hostnameAndPort;
        port = 80;
    }

    logMsg("Hostname: "+hostname);
    logMsg("Port: "+std::to_string(port));
    logMsg("Path: "+path);
    return 0;
}

int HttpClient::resolveDNS(){
    struct addrinfo config{};
    config.ai_family = AF_INET;

    struct addrinfo* result=nullptr;
    
    int status =getaddrinfo(hostname.c_str(), std::to_string(port).c_str(), &config, &result);
    if (status != 0) {
        logMsg(std::string("getaddrinfo error: ")+gai_strerror(status));
        freeaddrinfo(result);
        return 2;
    }
    ipAddrress = inet_ntoa(((sockaddr_in*)result->ai_addr)->sin_addr);
    logMsg("IP Address: "+ipAddrress);
    freeaddrinfo(result);
    return 0;
}

int HttpClient::startTcp(){
    in_addr remote{};
    if(inet_pton(AF_INET, ipAddrress.c_str(), &remote)!=1) return 2;
    try{
        tcp=std::make_unique<TCPConnectionManager>();
        connection=tcp->connect(ntohl(remote.s_addr), static_cast<std::uint16_t>(port));
    }
    catch(const std::exception& error){
        logMsg(std::string("TCP initialization failed: ")+error.what());
        return 2;
    }
    if(connection<0){
        logMsg("Error connecting to server");
        return 2;
    }
    logMsg("Connected to "+hostname+", ipAddr: "+ipAddrress+" on port "+std::to_string(port));
    return 0;
}

int HttpClient::sendReq(){
    std::string req = "GET " + path + " HTTP/1.1\r\nHost: " + hostnameAndPort + "\r\nConnection: close\r\n\r\n";
    size_t sent=0;
    while(sent<req.size()){
        ssize_t count=tcp->send(connection,
            reinterpret_cast<const std::uint8_t*>(req.data()+sent), req.size()-sent);
        if(count<=0){
            logMsg("Error sending request");
            return 2;
        }
        sent+=static_cast<size_t>(count);
    }
    logMsg("Request sent: "+std::to_string(sent)+" bytes");
    return 0;
}

int HttpClient::recvRes(){
    bool headerFinished=false;
    std::string header;
    std::ostringstream bodySteam;

    ssize_t recvedBytes;
    do {
        auto bytes=tcp->recv(connection);
        recvedBytes=bytes.size();
        const char* buffer=reinterpret_cast<const char*>(bytes.data());

        if (!headerFinished) {
            if(bytes.empty()) break;
            size_t searchFrom = header.size()>3 ? header.size()-3 : 0;
            header.append(buffer, recvedBytes);
            size_t headerEnd = header.find("\r\n\r\n", searchFrom);
            if(headerEnd!=std::string::npos){
                headerEnd += 4;
                std::string leftover = header.substr(headerEnd);
                header.resize(headerEnd);

                headerFinished=true;
                parseResHeaders(header);

                bool bodyAlreadyComplete = resHeader.bodyState==ResHeader::BodyState::CONTENT_LENGTH && resHeader.contentLength==0;
                if(leftover.empty() && !bodyAlreadyComplete) continue;

                bodySteam.write(leftover.data(), leftover.size());
                parseResBody(&bodySteam, leftover.size());
                if(resBody.complete || resBody.invalid) break;
                continue;
            }
        }
        else{
            if(!bytes.empty()) bodySteam.write(buffer, recvedBytes);
            parseResBody(&bodySteam, recvedBytes);
        }
    }
    while(recvedBytes>0 && !resBody.complete && !resBody.invalid);

    if(resBody.invalid){
        logMsg("Invalid response body received");
        return 2;
    }
    if(!headerFinished || !resBody.complete){
        logMsg("Response ended before it was complete");
        return 2;
    }
    
    logMsg("Response header received:\n"+header);
    logMsg("Response body received: "+std::to_string(resBody.length)+" bytes");
    return 0;
}

void HttpClient::parseResBody(std::ostringstream* bodyStream, ssize_t recvedBytes){
    if(resHeader.bodyState==ResHeader::BodyState::CHUNKED){
        return parseChunkedBody(bodyStream, recvedBytes);
    }
    else if(resHeader.bodyState==ResHeader::BodyState::CONTENT_LENGTH){
        return parseContentLengthBody(bodyStream, recvedBytes);
    }
    else{
        resBody.complete=recvedBytes==0;
        if(resBody.complete) resBody.body=bodyStream->str();
        resBody.length=bodyStream->str().size();
    }
}

void HttpClient::parseContentLengthBody(std::ostringstream* bodyStream, ssize_t recvedBytes){
    resBody.length += recvedBytes;
    resBody.complete = (resHeader.contentLength <= resBody.length);

    if(recvedBytes==0 && !resBody.complete){
        resBody.invalid=true;
        return;
    }

    if(resBody.complete) {
        resBody.body = bodyStream->str().substr(0, resHeader.contentLength);
        resBody.length = resHeader.contentLength;
        logMsg("Content-Length Body Length: "+std::to_string(resBody.length));
        logMsg("Content-Length Body Complete: "+std::to_string(resBody.complete));
    }
}

void HttpClient::parseChunkedBody(std::ostringstream* bodyStream, ssize_t recvedBytes){
    if(recvedBytes==0 && !resBody.complete){
        resBody.invalid=true;
        return;
    }
    std::string raw = bodyStream->str();
    size_t pos = resBody.processedLength;

    while (!resBody.complete && !resBody.invalid) {
        if (resBody.chunkState == ResBody::ChunkState::SIZE_LINE) {
            size_t end = raw.find("\r\n", pos);
            if (end == std::string::npos) break;

            std::string line = raw.substr(pos, end - pos);
            line = line.substr(0, line.find(';'));
            size_t used = 0;
            size_t size = 0;
            try{
                size = std::stoul(line, &used, 16); //convert to hex
                while (used < line.size() && (line[used] == ' ' || line[used] == '\t')) used++;
            } 
            catch (...){
                used = std::string::npos;
            }
            if (used != line.size()){
                logMsg("Invalid chunk size: "+line);
                resBody.invalid = true;
                break;
            }

            pos = end + 2;
            resBody.chunkSize = size;
            resBody.chunkState = (size == 0) ? ResBody::ChunkState::TRAILERS : ResBody::ChunkState::DATA;
        }
        else if (resBody.chunkState == ResBody::ChunkState::DATA){
            if (raw.size() - pos < resBody.chunkSize + 2) break;
            if (raw.compare(pos + resBody.chunkSize, 2, "\r\n") != 0) {
                logMsg("Missing CRLF after chunk data");
                resBody.invalid = true;
                break;
            }
            resBody.body.append(raw, pos, resBody.chunkSize);
            resBody.length += resBody.chunkSize;
            pos += resBody.chunkSize + 2;
            resBody.chunkState = ResBody::ChunkState::SIZE_LINE;
        }
        else{
            size_t end = raw.find("\r\n", pos);
            if (end == std::string::npos) break;
            bool blank = (end == pos);
            pos = end + 2;
            if (blank) resBody.complete = true;
        }
    }

    resBody.processedLength = pos;
    if (resBody.complete) {
        logMsg("Chunked Body Length: "+std::to_string(resBody.length));
        logMsg("Chunked Body Complete: "+std::to_string(resBody.complete));
    }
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
                resHeader.bodyState=ResHeader::BodyState::CONTENT_LENGTH;
                resHeader.contentLength=std::stoi(value);
            }
            else if(key=="transfer-encoding"){
                if(value.find("chunked")!=std::string::npos)
                    resHeader.bodyState=ResHeader::BodyState::CHUNKED;
            }
        }
    }
}

int HttpClient::writeBodyToFile(){
    if(outputFile.empty()){
        std::cout.write(resBody.body.c_str(), resBody.length);
        std::cout<<std::endl;
        return 0;
    }
    std::ofstream outFile(outputFile, std::ios::binary);
    if (!outFile) {
        logMsg("Error opening output file: "+outputFile);
        return 2;
    }
    outFile.write(resBody.body.c_str(), resBody.length);
    outFile.close();
    logMsg("Response body written to file: "+outputFile);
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
    if (connection >= 0) {
        tcp->close(connection);
        connection = -1;
        logMsg("TCP connection closed");
    }
    return 0;
}

void HttpClient::writeStatusLine(){
    std::cerr<<resHeader.statusLine<<std::endl;
}
