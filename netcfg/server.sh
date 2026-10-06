#!/bin/bash

IF_C="$1"

ip addr add 10.10.3.10/24 dev "$IF_C"
ip link set "$IF_C" up

sysctl -w net.ipv4.ip_forward=0
sysctl -w net.ipv4.conf.all.rp_filter=1
sysctl -w net.ipv4.conf.default.rp_filter=1
sysctl -w net.ipv4.conf."$IF_C".rp_filter=1

#route to lana and lanb thru r2
ip route add 10.10.1.0/24 via 10.10.3.1 dev "$IF_C"
ip route add 10.10.2.0/24 via 10.10.3.1 dev "$IF_C"