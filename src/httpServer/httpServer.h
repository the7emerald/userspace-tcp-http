#ifndef HTTPSERVER_H
#define HTTPSERVER_H

#include <string>
#include <cstddef>
#include "../tcp/tcp_connection_manager.h"

struct RequestLine{
    std::string method;
    std::string path;
    std::string version;
    bool valid=false;
};

struct ResponseHeader{
    int statusCode;
    std::string reasonPhrase;
    std::string contentType;
    std::string filePath;
    size_t contentLength=0;
    std::string body;
};

class HttpServer{
private:
    int port;
    std::string rootDir;
    std::string logFile;

    TCPConnectionManager tcp;
    int clientFd=-1;

    std::string reqHeader;
    RequestLine request;
    ResponseHeader resHeader;

    static constexpr int HEADER_TIMEOUT_MS=10000;

    static std::string getContentType(const std::string& path);

    int listenForClient();
    void handleClient();
    int getRequestHeader();
    int parseRequestHeader();
    bool sendAll(const char* data, size_t len);
    int sendResponseHeader();
    int sendResponseBody();
    int closeClient();  
    static const char* getReasonPhrase(int code);
    static bool getFileSize(const std::string& path, size_t& size);
    void prepareResponse();
    static bool canFindFile(const std::string& path);
    RequestLine checkValidRequestLine(const std::string& reqLine);

public:
    HttpServer(int p=8080, std::string r="./www", std::string l="");
    ~HttpServer();
    int run();
};

#endif