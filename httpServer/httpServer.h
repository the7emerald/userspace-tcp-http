#ifndef HTTPSERVER_H
#define HTTPSERVER_H

#include <string>
#include <cstddef>

class HttpServer{
private:
    int port;
    std::string rootDir;
    std::string logFile;

    int listenFd=-1;
    int clientFd=-1;

    std::string reqHeader;
    static constexpr int HEADER_TIMEOUT_MS=10000;

    static std::string getContentType(const std::string& path);

    int listenForClient();
    void handleClient();
    int getRequestHeader();
    int parseRequestHeader();
    int sendResponseHeader();
    int closeClient();  

public:
    HttpServer(int p=8080, std::string r="./www", std::string l="");
    ~HttpServer();
    int run();
};

#endif