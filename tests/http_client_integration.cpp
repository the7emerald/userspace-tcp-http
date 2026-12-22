#include "../src/httpClient/httpClient.h"
#include <iostream>
#include <string>
#include <vector>

// Paths served by an external rawServer.py fixture (not bundled), with the
// expected exit code. See tests/README.md before running this manual driver.
struct TestCase{
    std::string path;
    int expectedExit;
};

int main(){
    const std::string base = "http://127.0.0.1:8000";
    std::vector<TestCase> tests = {
        // chunked
        {"/chunked", 0},
        {"/chunked_ext", 0},
        {"/chunked_split", 0},
        {"/chunked_upper", 0},
        {"/chunked_both", 0},
        {"/chunked_extra", 0},
        {"/chunked_trunc", 2},
        {"/chunked_badsize", 2},
        {"/chunked_badcrlf", 2},
        // no Content-Length, no chunking
        {"/close", 0},
        {"/close404", 1},
        {"/close_empty", 0},
        {"/http10", 0},
        {"/204", 0},
        {"/binary", 0},
        // Content-Length
        {"/cl", 0},
        {"/cl_extra", 0},
        {"/cl_zero", 0},
        // header terminator split across recv calls
        {"/hdr_split", 0},
        {"/hdr_split_each", 0},
        {"/cl_trunc", 2},
        {"/redirect", 1},
        // {"/hang", 2},   // needs a receive timeout; takes a while
    };

    int failed = 0;
    for (const TestCase& t : tests) {
        std::string outFile = "out" + t.path.substr(1) + ".txt";
        std::cerr << "\n===== " << t.path << " =====" << std::endl;
        HttpClient client(base + t.path, outFile, "log.txt");
        int code = client.runClient();
        bool ok = (code == t.expectedExit);
        if (!ok) failed++;
        std::cout << (ok ? "PASS " : "FAIL ") << t.path
                  << "  exit=" << code << " expected=" << t.expectedExit << std::endl;
    }

    std::cout << "\n" << (tests.size() - failed) << "/" << tests.size() << " passed" << std::endl;
    return failed ? 1 : 0;
}
