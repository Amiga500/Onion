#!/bin/sh
# The address of wlan0 asked for, to be read in with "." (start_dhcp).
#
# udhcpc is started before the network is joined, when nobody hears it yet. By
# default it asks three times, every 3 s, and then not for 20 s: a join of 7 s
# or a few lost packets, and the address came 20 s late (robcodedev). Every
# second, and 3 s between one round and the next, as Open MainUI does. The
# default where this udhcpc has no -A.
start_dhcp() {
    _dhcp_often=""
    udhcpc --help 2>&1 | grep -q -- '-A' && _dhcp_often="-T 1 -t 10 -A 3"
    udhcpc -i wlan0 -s /etc/init.d/udhcpc.script $_dhcp_often > /dev/null 2>&1 &
}
