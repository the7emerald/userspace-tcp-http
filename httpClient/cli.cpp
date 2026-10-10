#include "httpClient.h"
#include <iostream>
#include <string>

static int usage(){
    std::cerr<<"Usage: run-client URL [-o OUTFILE] [--log LOGFILE]"<<std::endl;
    return 2;
}

int main(int argc, char* argv[]){
    std::string url, outFile, logFile;
    bool haveUrl=false, haveOut=false, haveLog=false;

    for(int i=1; i<argc; i++){
        std::string arg = argv[i];
        if(arg=="-o" || arg=="--log"){
            if(i+1>=argc) return usage();
            std::string value = argv[++i];
            if(arg=="-o"){
                if(haveOut || value.empty()) return usage();
                outFile=value; haveOut=true;
            }
            else{
                if(haveLog || value.empty()) return usage();
                logFile=value; haveLog=true;
            }
        }
        else if(!haveUrl && !arg.empty() && arg[0]!='-'){
            url=arg; haveUrl=true;
        }
        else return usage();
    }
    if(!haveUrl) return usage();

    HttpClient client(url, outFile, logFile);
    return client.runClient();
}
