#!/bin/bash

IF_A="$1"
IF_D="$2"

ip addr add 10.10.1.10/24 dev "$IF_A"
ip addr add 10.10.4.2/30 dev "$IF_D"

#enable the interfaces
ip link set "$IF_A" up
ip link set "$IF_D" up

#disbale forwarding
sysctl -w net.ipv4.ip_forward=0

#loose reverse-path filtering
sysctl -w net.ipv4.conf.all.rp_filter=2
sysctl -w net.ipv4.conf.default.rp_filter=2
sysctl -w net.ipv4.conf."$IF_A".rp_filter=2
sysctl -w net.ipv4.conf."$IF_D".rp_filter=2

#route to lanb and lanc via r1
ip route add 10.10.2.0/24 via 10.10.1.1 dev "$IF_A"
ip route add 10.10.3.0/24 via 10.10.1.1 dev "$IF_A"