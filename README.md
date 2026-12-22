# Userspace TCP and HTTP

A Linux networking project that implements TCP in C++17 over raw IPv4
sockets, with an HTTP client and a static-file HTTP server using that transport.
The kernel still supplies routing and raw packet I/O; TCP packet handling,
connection state, buffering, retransmission, and congestion control live in this
project.

Authors: **Ishir Gupta** and **Harit Mangal**.

## What is implemented

- IPv4 and TCP header serialization, parsing, and checksums.
- TCP connection setup and teardown, send/receive buffers, cumulative ACKs,
  out-of-order reception, retransmission timers, and Reno-style congestion control.
- An HTTP GET client with Content-Length, chunked, and connection-close response
  framing; response bodies can be written to a file or standard output.
- A static-file server supporting GET and HEAD, directory `index.html` files,
  basic content types, and error responses.
- Network configuration scripts for a four-node lab with asymmetric routing.

## Requirements and build

- Linux with a C++17 compiler (`g++` by default) and GNU Make.
- Root privileges or `CAP_NET_RAW` to run either application; building needs no
  special privileges.
- For the VM lab: `iproute2`, `sysctl`, and `iptables`, with administrative access
  inside each VM. See the [network setup](docs/network-lab.md).

```sh
make -j2             # build both applications
make client          # build only build/cli
make server          # build only build/server
make test            # compile the manual integration driver; does not run tests
make clean           # remove generated build products
```

Build products go into `build/`. `CXX`, `CXXFLAGS`, and `BUILD` can be overridden
when invoking Make. The launch scripts use the default `build/` directory and
automatically build their application if needed.

## Usage

Run from the repository root. Configure the isolated lab and its TCP reset rules
as described in [docs/network-lab.md](docs/network-lab.md) first. A raw TCP socket
requires this setup even when the peer uses a normal kernel TCP socket.

On the server VM:

```sh
make server
sudo ./server/run-server -p 8080 -d ./examples/www --log /tmp/tcp-http-server.log
```

On the client VM, using the server's lab address:

```sh
make client
sudo ./client/run-client http://10.10.3.10:8080/index.html \
  -o /tmp/tcp-http-index.html --log /tmp/tcp-http-client.log
cmp examples/www/index.html /tmp/tcp-http-index.html
```

```text
./server/run-server [-p PORT] [-d DOCROOT] [--log LOGFILE]
./client/run-client URL [-o OUTFILE] [--log LOGFILE]
```

The server defaults to port `8080` and document root `./www`, relative to the
current working directory. Pass `-d ./examples/www` to use the included sample.
The client accepts `http://` URLs, resolves IPv4 addresses, and writes the body to
standard output unless `-o` is provided. Its exit codes are `0` for a 2xx response,
`1` for other HTTP status codes, and `2` for usage, transport, or parsing errors.
`--log` writes TCP segment metadata and truncates any existing file at that path.
Stop the server with Ctrl-C.

## Layout

| Path | Contents |
| --- | --- |
| `src/ipv4/` | IPv4 headers and raw socket I/O |
| `src/tcp/` | TCP packets, connection management, and buffers |
| `src/httpClient/`, `src/httpServer/` | HTTP applications |
| `src/common/` | Shared byte utilities |
| `client/`, `server/` | Existing launch entry points |
| `netcfg/` | Per-node lab configuration scripts |
| `examples/www/` | Sample document root |
| `tests/` | Manual HTTP integration driver and its requirements |
| `docs/` | Lab instructions and original report |

## Status and verification

This is an experimental implementation, not a production TCP stack or web server.
It uses IPv4 and plaintext HTTP; TLS, HTTP/2, and HTTP/3 are not implemented. The
server handles one connection at a time. The report describes the original VM
experiments and known design limitations, including the absence of TCP TIME_WAIT.

Local verification covers a full rebuild of both applications and the existing
integration driver, shell syntax, and CLI argument rejection. To rebuild and
check the scripts:

```sh
make -B -j2 all test
for script in client/run-client server/run-server netcfg/*.sh; do
  bash -n "$script" || exit 1
done
```

`make test` only compiles the driver. Its original `rawServer.py` fixture is
absent from this checkout, so the 22 HTTP framing cases require that external
fixture and a configured raw-socket environment; see [tests/README.md](tests/README.md).
These build and CLI checks do not establish end-to-end TCP interoperability or
protocol conformance.
