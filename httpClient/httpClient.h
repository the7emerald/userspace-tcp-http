#ifndef HTTPCLIENT_H
#define HTTPCLIENT_H

#include <string>
#include <fstream>
#include <memory>
#include "../tcp/tcp_connection_manager.h"

struct ResHeader{
    std::string statusLine;
    int contentLength;
    int statusCode=-1;

    enum class BodyState { NONE, CHUNKED, CONTENT_LENGTH };
    BodyState bodyState=BodyState::NONE;

    ResHeader() : contentLength(0) {}
    ResHeader(std::string statusLine, int contentLength, BodyState bodyState)
        : statusLine(statusLine), contentLength(contentLength), bodyState(bodyState) {}
};

struct ResBody{
    std::string body;
    int length;
    bool complete;

    enum class ChunkState { SIZE_LINE, DATA, TRAILERS };
    ChunkState chunkState=ChunkState::SIZE_LINE;
    size_t chunkSize=0;     
    size_t processedLength=0; 
    bool invalid=false;

    ResBody() : length(0), complete(false) {}
    ResBody(std::string body, int length, bool complete) : body(body), length(length), complete(complete) {}
};

class HttpClient{
private:
    std::string outputFile,logFile;
    std::ofstream logStream;
    bool logFailed=false;
    int port;
    std::string hostname;
    std::string path;
    std::string hostnameAndPort;
    std::string ipAddrress;
    std::string url;
    ResHeader resHeader;
    ResBody resBody;

    std::unique_ptr<TCPConnectionManager> tcp;
    int connection=-1;

    int parseUrl();
    int resolveDNS();
    int startTcp();
    int sendReq();
    int recvRes();
    int closeTcp();
    void logMsg(const std::string& msg);
    int accountLogErrors(int code);   
    void parseResHeaders(std::string headers);
    void parseResBody(std::ostringstream* bodyStream, ssize_t recvedBytes);
    void parseChunkedBody(std::ostringstream* bodyStream, ssize_t recvedBytes);
    void parseContentLengthBody(std::ostringstream* bodyStream, ssize_t recvedBytes);
    int writeBodyToFile();
    void parseStatusLine();
    void writeStatusLine();

    
public:
    HttpClient(std::string url, std::string oFile="", std::string lFile="");    
    ~HttpClient();
    int runClient();
};


#endif