#include "httpServer.h"
#include "lowLayer.h"

#include <chrono>
#include <algorithm>
#include <cctype>
#include <iostream>
#include <unordered_map>
#include <cstring>
#include <sstream>


std::string HttpServer::getContentType(const std::string& path){
    static const std::unordered_map<std::string, std::string> types={
        {".html", "text/html"},
        {".htm",  "text/html"},
        {".txt",  "text/plain"},
        {".css",  "text/css"},
        {".js",   "application/javascript"},
        {".json", "application/json"},
        {".png",  "image/png"},
        {".jpg",  "image/jpeg"},
        {".jpeg", "image/jpeg"},
        {".gif",  "image/gif"},
        {".pdf",  "application/pdf"},
    };

    static const std::string defaultType="application/octet-stream";

    size_t slash=path.find_last_of('/');
    size_t dot=path.find_last_of('.');
    if(dot==std::string::npos || (slash!=std::string::npos && dot<slash))
        return defaultType;

    std::string ext=path.substr(dot);
    std::transform(ext.begin(), ext.end(), ext.begin(),
    [](unsigned char ch){ return std::tolower(ch); });

    auto it=types.find(ext);
    return it!=types.end() ? it->second : defaultType;
}

HttpServer::HttpServer(int p, std::string r, std::string l){
    port=p;
    rootDir=r;
    logFile=l;
}

HttpServer::~HttpServer(){
    closeClient();
    LOWcloseServer(listenFd);
    listenFd=-1;
}

int HttpServer::run(){
    return listenForClient();
}

int HttpServer::closeClient(){
    if(clientFd<0) return 0;
    int rc=LOWcloseClient(clientFd);
    clientFd=-1;
    return rc;
}

int HttpServer::listenForClient(){
    listenFd=LOWstartServerFd(port);
    if(listenFd<0) return 1;

    while(true){
        clientFd=LOWacceptClient(listenFd);
        if(clientFd<0) continue;

        handleClient();
        closeClient();
    }
    return 0;
}

void HttpServer::handleClient(){
    std::cerr<<"Handling client "<<clientFd<<std::endl;

    int rc=getRequestHeader();
    if(rc==1){
        closeClient();
        return;
    }
    parseRequestHeader();
    // sendResponseHeader();
    closeClient();
}

int HttpServer::getRequestHeader(){
    std::cerr<<"get request header "<<clientFd<<std::endl;

    const auto deadline=std::chrono::steady_clock::now()+std::chrono::milliseconds(HEADER_TIMEOUT_MS);
    std::ostringstream headerStream;

    char buffer[4096];
    do{
        auto remaining=std::chrono::duration_cast<std::chrono::milliseconds>(deadline-std::chrono::steady_clock::now()).count();
        if(remaining<=0){
            std::cerr<<"Request head timed out"<<std::endl;
            return 1;
        }

        int p=LOWpollClient(clientFd, static_cast<int>(remaining));
        if(p<=0){
            std::cerr<<"Request head timed out"<<std::endl;
            return 1;
        }

        int rcvedBytes=LOWrecvClient(clientFd, buffer, sizeof(buffer)-1);
        if(rcvedBytes<=0) return 1;
        buffer[rcvedBytes]='\0';
        headerStream.write(buffer, rcvedBytes);
    }
    while(std::strstr(buffer, "\r\n\r\n")==nullptr);

    reqHeader=headerStream.str();
    std::cerr<<"Request header received:\n"<<reqHeader<<std::endl;
    return 0;
}

int parseRequestHeader(){
    return 0;
}
