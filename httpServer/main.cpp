#include "httpServer.h"
#include <iostream>
#include <string>

static int usage(){
    std::cerr<<"Usage: run-server [-p PORT] [-d DOCROOT] [--log LOGFILE]"<<std::endl;
    return 2;
}

int main(int argc, char* argv[]){
    int port=8080;
    std::string rootDir="./www", logFile;
    bool havePort=false, haveRoot=false, haveLog=false;

    for(int i=1; i<argc; i++){
        std::string arg = argv[i];
        if(arg!="-p" && arg!="-d" && arg!="--log") return usage();
        if(i+1>=argc) return usage();
        std::string value = argv[++i];
        if(value.empty()) return usage();

        if(arg=="-p"){
            if(havePort) return usage();
            try{
                size_t pos;
                port=std::stoi(value, &pos);
                if(pos!=value.size() || port<1 || port>65535) return usage();
            }catch(...){ return usage(); }
            havePort=true;
        }
        else if(arg=="-d"){
            if(haveRoot) return usage();
            rootDir=value; haveRoot=true;
        }
        else{
            if(haveLog) return usage();
            logFile=value; haveLog=true;
        }
    }

    try{
        HttpServer server(port, rootDir, logFile);
        return server.run();
    }catch(const std::exception& error){
        std::cerr<<error.what()<<std::endl;
        return 1;
    }
}
