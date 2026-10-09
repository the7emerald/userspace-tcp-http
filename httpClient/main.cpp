#include "httpClient.h"
#include <iostream>

int main(){
    HttpClient client0("http://127.0.0.1:8000/a.txt", "output.txt", "log.txt");
    HttpClient client1("http://127.0.0.1:8000/bin.bin", "output.txt", "log.txt");

    std::cout<<"\n\n\n";
    client0.runClient();
    std::cout<<"\n\n\n";
    client1.runClient();
    
    return 0;
}