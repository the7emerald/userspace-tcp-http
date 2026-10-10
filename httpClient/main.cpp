#include "httpClient.h"
#include <iostream>

int main(){
    HttpClient client0("http://127.0.0.1:8000/a.txt", "output0.txt", "log.txt");
    HttpClient client1("http://127.0.0.1:8000/bin.bin", "output1.txt", "log.txt");
    HttpClient client2("http://127.0.0.1:8000/test.bin", "", "log.txt");

    std::cout<<"\n\n\n";
    std::cout<<client0.runClient()<<std::endl;
    std::cout<<"\n\n\n";
    std::cout<<client1.runClient()<<std::endl;
    std::cout<<"\n\n\n";
    std::cout<<client2.runClient()<<std::endl;

    return 0;
}