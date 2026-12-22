# Four-node network lab

The scripts in `netcfg/` reproduce the original assignment topology. Use isolated
Linux VMs with dedicated lab interfaces. They add addresses and routes, change
forwarding and reverse-path filtering, and are not idempotent. They do not create
the VMs or virtual links. Take a VM snapshot before configuration; restore it to
reset the lab.

## Links and addresses

| Link | Subnet | Endpoints |
| --- | --- | --- |
| LAN A | `10.10.1.0/24` | Client `.10`, router 1 `.1` |
| LAN B | `10.10.2.0/24` | Router 1 `.1`, router 2 `.2` |
| LAN C | `10.10.3.0/24` | Router 2 `.1`, server `.10` |
| Link D | `10.10.4.0/30` | Router 2 `.1`, client `.2` |

Client-to-server traffic follows client → router 1 → router 2 → server. Return
traffic follows server → router 2 → client over Link D. Loose reverse-path
filtering on the client and router 2 allows those asymmetric paths.

## Configure each VM

Identify interfaces with `ip -br link`; map them to the virtual links before
running these commands. Replace the uppercase placeholders with actual interface
names. Run each command on its corresponding VM, from the repository root:

```sh
# Client
sudo bash netcfg/client.sh CLIENT_LAN_A CLIENT_LINK_D
# Router 1
sudo bash netcfg/r1.sh R1_LAN_A R1_LAN_B
# Router 2
sudo bash netcfg/r2.sh R2_LAN_B R2_LAN_C R2_LINK_D
# Server
sudo bash netcfg/server.sh SERVER_LAN_C
```

The scripts take positional interface arguments; they do not validate those
arguments. Check `ip -br addr`, `ip route`, and connectivity on every node before
starting the applications. Routers forward packets through the kernel and do not
need the custom TCP applications.

## Suppress kernel TCP resets

Linux's kernel TCP stack does not know about connections maintained by this
project's raw sockets. It can send resets that terminate those connections. The
applications and network scripts do not configure firewall rules automatically.

For the README example on port 8080, add the following narrowly scoped rules only
inside the lab VMs that run the custom stack:

```sh
# Client VM, when using this project's client against 10.10.3.10:8080
sudo iptables -I OUTPUT -p tcp -s 10.10.1.10 -d 10.10.3.10 \
  --sport 61000:65535 --dport 8080 --tcp-flags RST RST -j DROP

# Server VM, when using this project's server on port 8080
sudo iptables -I OUTPUT -p tcp -s 10.10.3.10 -d 10.10.1.10 \
  --sport 8080 --tcp-flags RST RST -j DROP
```

Use the client rule for the custom client, the server rule for the custom server,
and both when using both applications. A standard client or server uses the
kernel stack and needs no reset suppression on its own node. Adjust addresses and
ports if you change the example.

Run the server and client commands from the README on their respective VMs. The
included `index.html` provides a small file to compare with `cmp`; this is a manual
smoke check, not a comprehensive transport test. The custom server can also be
accessed from the client VM with:

```sh
curl http://10.10.3.10:8080/index.html -o /tmp/curl-index.html
cmp examples/www/index.html /tmp/curl-index.html
```

After stopping the applications, remove the rules on the same VMs:

```sh
# Client VM
sudo iptables -D OUTPUT -p tcp -s 10.10.1.10 -d 10.10.3.10 \
  --sport 61000:65535 --dport 8080 --tcp-flags RST RST -j DROP
# Server VM
sudo iptables -D OUTPUT -p tcp -s 10.10.3.10 -d 10.10.1.10 \
  --sport 8080 --tcp-flags RST RST -j DROP
```

The [original report](report.pdf) records the earlier lab runs, screenshots, and
TCP design discussion. Its original command paths and external capture link are
historical references.
