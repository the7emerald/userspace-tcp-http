# COL334 A3

## Team Members

- Ishir Gupta, 2024CS10452
- Harit Mangal, 2024CS50497

## Language and Compiler

The project is written in C++17 and compiled with `g++`. It requires GNU Make and a `g++` version with C++17 support.

## Build

On Linux, run the following command from the submission directory:

```sh
make
```

This builds both the client and server. Build products are placed in `build/`. The launch scripts also build their respective programs automatically when needed.

## Run

Run the network configuration scripts from `netcfg/` on the matching client, router 1, router 2, and server nodes. They modify network interfaces and routing, so run them with the privileges required by your environment.

```sh
sudo ./server/run-server [-p PORT] [-d DOCROOT] [--log LOGFILE]
sudo ./client/run-client URL [-o OUTFILE] [--log LOGFILE]
```

The server defaults to port 8080 and document root `./www`. The client writes the response body to standard output unless `-o` is supplied.

## Layout

- `src/ipv4/`: IPv4 packet and raw socket handling
- `src/tcp/`: TCP packets, connection management, and buffers
- `src/httpClient/` and `src/httpServer/`: HTTP application code
- `src/common/`: shared byte utilities
- `netcfg/`: node configuration scripts

Run `make clean` to remove generated build files.
