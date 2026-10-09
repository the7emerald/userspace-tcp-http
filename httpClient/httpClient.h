#include <string>

class HttpClient{
private:
    std::string outputFile,logFile;
    int port;
    std::string hostname;
    std::string path;
    std::string hostNamePort;
    std::string ipAddrress;
    std::string url;

    int socketFd;

    void parseUrl();
    void resolveDNS();
    void startTcp();
    void sendReq();
    void recvRes();
    void closeTcp();    
    std::string parseResHeaders(std::string headers);
    
    public:
    HttpClient(std::string url, std::string oFile, std::string lFile);    
    ~HttpClient();
    int runClient();
};