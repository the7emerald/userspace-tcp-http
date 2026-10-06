#!/bin/bash

IF_A="$1"
IF_B="$2"

ip addr add 10.10.1.1/24 dev "$IF_A"
ip addr add 10.10.2.1/24 dev "$IF_B"
ip link set "$IF_A" up
ip link set "$IF_B" up

#enable forwarding
sysctl -w net.ipv4.ip_forward=1

#strict reverse-path filtering
sysctl -w net.ipv4.conf.all.rp_filter=1
sysctl -w net.ipv4.conf.default.rp_filter=1
sysctl -w net.ipv4.conf."$IF_A".rp_filter=1
sysctl -w net.ipv4.conf."$IF_B".rp_filter=1

#single route to networks not directly conencted to r1
ip route add 10.10.0.0/22 via 10.10.2.2 dev "$IF_B"