# Firewall

Open **Settings → Network → Firewall**. The firewall
starts disabled. Enabling it installs a dual-stack nftables filter with
default actions of **drop** for `input` and `forward`, and **accept** for
`output`.

| Chain | Traffic | Interface field |
| --- | --- | --- |
| `input` | To a service on the NanoKVM, including its Web UI and SSH | In. Interface |
| `forward` | Routed through the NanoKVM, such as USB Internet sharing | In. Interface |
| `output` | Originating from the NanoKVM | Out. Interface |

Rules are evaluated in order within their chain. The first matching enabled
rule decides whether to `accept` or `drop` the packet. Use a source or
destination IPv4 or IPv6 address or CIDR, an interface name, and optionally
`tcp` or `udp` with a destination port. An empty match field accepts any
value in that field. The built-in rules before the user list permit loopback,
DHCP, IPv6 neighbor discovery and essential ICMP errors. They drop invalid
connection states and allow related packets and tracked replies. Original
direction packets, including packets on existing inbound connections, still
go through the user rules.

**Allow management from my address** puts an accept rule for the current TCP peer
and web port at the top of the draft. It takes effect when you select **Apply**.

Start with an `input` accept rule for your management address or subnet. To
limit it to one service, specify its destination port. For example, HTTPS
often uses `tcp` port `443` and SSH often uses `tcp` port `22`. Port-based
rules for the Web UI may require additional rules for media, discovery and VPN
traffic. The client address shown is the TCP peer seen by the NanoKVM. When
using a reverse proxy, it is the proxy's address.

**Apply** checks the candidate using nftables, then starts a two-minute network
trial. Your browser probes the device after the new rules are active and
confirms the change automatically on success. The probe must pass the filter
even if the browser reuses its connection. Failure to confirm or a restart
before confirmation restores the previous filter. If a confirmed filter later
blocks access, use the [boot partition bypass](SETTINGS-RECOVERY.md#recover-access-when-a-firewall-rule-blocks-management).

## Automatic service rules

Enter IPv4 or IPv6 source addresses or CIDRs under **Automatic service rules**,
then select **Apply**. **Add my address** fills in the current client address.
An empty source list leaves automatic access disabled.

The firewall checks listening sockets every three seconds and shows the
service, protocol, port and destination of each automatic allowance. It
recognizes the Web UI, SSH, RTSP, VNC, IPMI, mDNS, Redfish
discovery (SSDP), SNMP and TCP OpenVPN. Stopping a
listener removes its allowance on the next successful check. The kernel also
expires permissions after ten seconds if the checks stop. Manual Filter Rules
are evaluated first and can deny an otherwise allowed connection.

The [computer log](COMPUTER-LOG.md) has a list of senders of its own. While it is
received, its UDP port is allowed to those senders only, also when the source
list here is empty.

Open **Active rules** to read the filter and packet counters currently loaded in the kernel.

The NanoKVM server loads the filter when it starts, before it opens the Web UI.
SSH and other services that start earlier can be reached without the filter
for the first seconds after a boot, and as long as the server does not run or
cannot load the filter (`firewall startup failed` in the log).

NanoKVM replaces only `table inet nkos_fw` in one transaction. Other nftables
tables can still enforce their own policy.
