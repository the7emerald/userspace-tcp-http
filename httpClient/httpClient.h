#ifndef HTTPCLIENT_H
#define HTTPCLIENT_H

#include <string>

struct ResHeader{
    std::string statusLine;
    int contentLength;
    bool isChunked;
    int statusCode=-1;

    ResHeader() : contentLength(0), isChunked(false) {}
    ResHeader(std::string statusLine, int contentLength, bool isChunked)
        : statusLine(statusLine), contentLength(contentLength), isChunked(isChunked) {}
};

struct ResBody{
    std::string body;
    int length;
    bool complete;

    ResBody() : length(0), complete(false) {}
    ResBody(std::string body, int length, bool complete) : body(body), length(length), complete(complete) {}
};

class HttpClient{
private:
    std::string outputFile,logFile;
    int port;
    std::string hostname;
    std::string path;
    std::string hostnameAndPort;
    std::string ipAddrress;
    std::string url;
    ResHeader resHeader;
    ResBody resBody;

    int socketFd;

    int parseUrl();
    int resolveDNS();
    int startTcp();
    int sendReq();
    int recvRes();
    int closeTcp();    
    void parseResHeaders(std::string headers);
    void parseResBody(std::ostringstream* bodyStream, ssize_t recvedBytes);
    void parseChunkedBody(std::ostringstream* bodyStream, ssize_t recvedBytes);
    void parseContentLengthBody(std::ostringstream* bodyStream, ssize_t recvedBytes);
    int writeBodyToFile();
    void parseStatusLine();

    
public:
    HttpClient(std::string url, std::string oFile, std::string lFile);    
    ~HttpClient();
    int runClient();
};


#endif