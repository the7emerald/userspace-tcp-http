# Manual integration driver

`http_client_integration.cpp` is the existing HTTP response-framing driver,
relocated from `src/httpClient/main.cpp` to keep test code separate from the
application entry point. Build it with:

```sh
make test
```

This produces `build/testclient` and **does not execute any cases**.

The driver expects an external `rawServer.py` fixture at
`http://127.0.0.1:8000`. That fixture is not included in this repository. A normal
static-file server cannot replace it: the 22 cases include deliberately malformed
or truncated HTTP responses, split headers, and chunked-encoding variants.

If that original fixture is available, run it in an isolated Linux environment,
configure raw socket privileges and scoped kernel TCP reset suppression, then run
`sudo ./build/testclient`. It writes `out*.txt` response files and `log.txt` in the
current working directory. The driver returns nonzero when an expected exit code
does not match. Without the fixture, its results are not a valid integration run.

For a basic client/server transfer, use the four-node lab walkthrough in
[docs/network-lab.md](../docs/network-lab.md). The local verification described in
the README covers compilation, shell syntax, and invalid-argument checks; the
privileged integration driver requires the external fixture.
