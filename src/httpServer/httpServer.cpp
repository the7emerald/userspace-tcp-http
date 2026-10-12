#include "httpServer.h"

#include <chrono>
#include <algorithm>
#include <cctype>
#include <iostream>
#include <unordered_map>
#include <cstring>
#include <sstream>
#include <fstream>
#include <sys/stat.h>

bool HttpServer::canFindFile(const std::string& path){
    struct stat st;
    return stat(path.c_str(), &st)==0 && S_ISREG(st.st_mode);
}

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

const char* HttpServer::getReasonPhrase(int code){
    switch(code){
        case 200: return "OK";
        case 400: return "Bad Request";
        case 403: return "Forbidden";
        case 404: return "Not Found";
        case 501: return "Not Implemented";
        default:  return "Internal Server Error";
    }
}

bool HttpServer::getFileSize(const std::string& path, size_t& size){
    struct stat st;
    if(stat(path.c_str(), &st)!=0 || !S_ISREG(st.st_mode)) return false;
    size=static_cast<size_t>(st.st_size);
    return true;
}

void HttpServer::prepareResponse(){
    resHeader.body.clear();
    resHeader.contentLength=0;

    resHeader.statusCode=resHeader.statusCode;
    resHeader.contentType="text/html";

    if(resHeader.statusCode==200){
        if(getFileSize(resHeader.filePath, resHeader.contentLength)){
            resHeader.contentType=getContentType(resHeader.filePath);
            return;
        }
        resHeader.statusCode=404;
    }

    resHeader.body="<html><head><title>"+std::to_string(resHeader.statusCode)+" "+getReasonPhrase(resHeader.statusCode)+"</title></head><body><h1>"+std::to_string(resHeader.statusCode)+" "+getReasonPhrase(resHeader.statusCode)+"</h1></body></html>\n";
    resHeader.contentLength=resHeader.body.size();
}

HttpServer::HttpServer(int p, std::string r, std::string l){
    port=p;
    rootDir=r;
    logFile=l;
}

HttpServer::~HttpServer(){
    closeClient();
    tcp.unlisten(port);
}

int HttpServer::run(){
    if(!logFile.empty() && !tcp.openLog(logFile)){
        std::cerr<<"Cannot write to log file: "<<logFile<<std::endl;
        return 1;
    }
    return listenForClient();
}

int HttpServer::closeClient(){
    reqHeader.clear();
    request=RequestLine{};
    resHeader=ResponseHeader{};

    if(clientFd<0) return 0;
    tcp.close(clientFd);
    clientFd=-1;
    return 0;
}

int HttpServer::listenForClient(){
    tcp.listen(port);

    while(true){
        clientFd=tcp.accept(port);
        if(clientFd<0) continue;

        handleClient();
        closeClient();
        if(tcp.hasLogError()) break;
    }
    std::cerr<<"Cannot write to log file: "<<logFile<<std::endl;
    return 1;
}

void HttpServer::handleClient(){
    std::cerr<<"Handling client "<<clientFd<<std::endl;

    int rc=getRequestHeader();
    if(rc==1){
        closeClient();
        return;
    }
    parseRequestHeader();
    prepareResponse();
    std::cerr<<"Response prepared: "<<resHeader.statusCode<<" "<<resHeader.contentType<<" "<<resHeader.contentLength<<std::endl;
    std::cerr<<"Response body: "<<resHeader.body<<std::endl;
    if(sendResponseHeader()==0) sendResponseBody();
    closeClient();
}

int HttpServer::getRequestHeader(){
    std::cerr<<"get request header "<<clientFd<<std::endl;

    const auto deadline=std::chrono::steady_clock::now()+std::chrono::milliseconds(HEADER_TIMEOUT_MS);
    reqHeader.clear();

    do{
        auto remaining=std::chrono::duration_cast<std::chrono::milliseconds>(deadline-std::chrono::steady_clock::now()).count();
        if(remaining<=0){
            std::cerr<<"Request head timed out"<<std::endl;
            return 1;
        }

        auto bytes=tcp.recv(clientFd, static_cast<int>(remaining));
        if(bytes.empty()){
            std::cerr<<(tcp.isEndOfStream(clientFd) || tcp.isClosed(clientFd) ? "Client closed connection" : "Request head timed out")<<std::endl;
            return 1;
        }
        reqHeader.append(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    }
    while(reqHeader.find("\r\n\r\n")==std::string::npos);

    std::cerr<<"Request header received:\n"<<reqHeader<<std::endl;
    return 0;
}

RequestLine HttpServer::checkValidRequestLine(const std::string& reqLine){
    RequestLine request;
    request.valid=false;

    size_t sp1=reqLine.find(' ');
    if(sp1==std::string::npos){
        std::cerr<<"Invalid request line: "<<reqLine<<std::endl;
        return request;
    }
    size_t sp2=reqLine.find(' ', sp1+1);
    if(sp2==std::string::npos){
        std::cerr<<"Invalid request line: "<<reqLine<<std::endl;
        return request;
    }
    
    request.method=reqLine.substr(0, sp1);
    request.path=reqLine.substr(sp1+1, sp2-sp1-1);
    request.version=reqLine.substr(sp2+1);

    if(request.method.empty() || request.path.empty() || request.version.empty()){
        std::cerr<<"Invalid request line: "<<reqLine<<std::endl;
        return request;
    }

    if(request.version!="HTTP/1.0" && request.version!="HTTP/1.1" && request.version!="HTTP/2.0" && request.version!="HTTP/3.0"){
        std::cerr<<"Unsupported HTTP version: "<<request.version<<std::endl;
        return request;
    }

    std::cerr<<"Valid request line: "<<reqLine<<std::endl;
    request.valid=true;
    return request;
}

int HttpServer::parseRequestHeader(){
    std::string reqLine;
    request=RequestLine{};
    size_t pos=reqHeader.find("\r\n");
    if(pos==std::string::npos) return resHeader.statusCode=400;
    reqLine=reqHeader.substr(0, pos);

    RequestLine parsedReqLine = checkValidRequestLine(reqLine);
    request=parsedReqLine;
    if(!parsedReqLine.valid)return resHeader.statusCode=400;
    if(parsedReqLine.path[0]!='/'){
        std::cerr<<"Invalid request path: "<<parsedReqLine.path<<std::endl;
        return resHeader.statusCode=400;
    }
    if(parsedReqLine.method!="GET" && parsedReqLine.method!="HEAD"){
        std::cerr<<"Unsupported HTTP method: "<<parsedReqLine.method<<std::endl;
        return resHeader.statusCode=501;
    }

    size_t queryStartPos = parsedReqLine.path.find('?');
    std::string queryFree = parsedReqLine.path.substr(0, queryStartPos);

    size_t doubleDotPos=queryFree.find("/..");
    while(doubleDotPos!=std::string::npos){
        if(queryFree.size()==doubleDotPos+3 || queryFree[doubleDotPos+3]=='/'){
            std::cerr<<"Directory traversal attempt: "<<queryFree<<std::endl;
            return resHeader.statusCode=403;
        }
        doubleDotPos=queryFree.find("/..", doubleDotPos+3);
    }

    std::string filePath = rootDir+ queryFree;
    struct stat st;
    if(filePath.back()=='/' || (stat(filePath.c_str(), &st)==0 && S_ISDIR(st.st_mode))){
        if(filePath.back()!='/') filePath+='/';
        filePath+="index.html";
    }

    if(!canFindFile(filePath)){
        std::cerr<<"File not found: "<<filePath<<std::endl;
        return resHeader.statusCode=404;
    }

    resHeader.filePath=filePath;
    std::cerr<<"File found: "<<filePath<<std::endl;
    return resHeader.statusCode=200;
}

bool HttpServer::sendAll(const char* data, size_t len){
    size_t sent=0;
    while(sent<len){
        ssize_t count=tcp.send(clientFd,
            reinterpret_cast<const std::uint8_t*>(data+sent), len-sent);
        if(count<=0) return false;
        sent+=static_cast<size_t>(count);
    }
    return true;
}

int HttpServer::sendResponseHeader(){
    std::ostringstream responseStream;
    responseStream<<"HTTP/1.1 "<<resHeader.statusCode<<" "<<getReasonPhrase(resHeader.statusCode)<<"\r\n";
    responseStream<<"Content-Type: "<<resHeader.contentType<<"\r\n";
    responseStream<<"Content-Length: "<<resHeader.contentLength<<"\r\n";
    responseStream<<"Connection: close\r\n";
    responseStream<<"\r\n";

    std::string header=responseStream.str();
    if(!sendAll(header.data(), header.size())){
        std::cerr<<"Failed to send response header"<<std::endl;
        return 1;
    }
    return 0;
}

int HttpServer::sendResponseBody(){
    if(request.method=="HEAD") return 0;

    if(resHeader.statusCode!=200){
        if(!sendAll(resHeader.body.data(), resHeader.body.size())){
            std::cerr<<"Failed to send response body"<<std::endl;
            return 1;
        }
        return 0;
    }

    std::ifstream file(resHeader.filePath, std::ios::binary);
    if(!file){
        std::cerr<<"Failed to open "<<resHeader.filePath<<std::endl;
        return 1;
    }

    char buffer[8192];
    size_t remaining=resHeader.contentLength;
    while(remaining>0 && file){
        file.read(buffer, std::min(sizeof(buffer), remaining));
        std::streamsize got=file.gcount();
        if(got<=0) break;
        if(!sendAll(buffer, got)){
            std::cerr<<"Failed to send file data"<<std::endl;
            return 1;
        }
        remaining-=got;
    }
    if(remaining>0){
        std::cerr<<"File shorter than Content-Length"<<std::endl;
        return 1;
    }
    return 0;
}
