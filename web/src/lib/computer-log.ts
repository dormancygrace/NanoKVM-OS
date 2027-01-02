// The commands that make a Linux computer send its log to the NanoKVM
// (docs/COMPUTER-LOG.md), ready to paste. The address and the MAC are the
// NanoKVM's own, as it reports them.

export type LogTarget = { address: string; mac: string; port: number };

// syslog's names of the levels, 0 to 7
const levels = ['emerg', 'alert', 'crit', 'err', 'warning', 'notice', 'info', 'debug'];

export const rsyslogCommands = ({ address, port }: LogTarget, level: number) =>
  `sudo tee /etc/rsyslog.d/90-nanokvm.conf <<'EOF'
*.${levels[level]} action(type="omfwd" target="${address}" port="${port}" protocol="udp" template="RSYSLOG_SyslogProtocol23Format")
EOF
sudo systemctl restart rsyslog
logger -p user.err "NanoKVM test"`;

// A service and not a module option: the network card has no name yet when the
// modules are loaded.
export const netconsoleCommands = ({ address, mac, port }: LogTarget) =>
  `sudo tee /etc/systemd/system/nanokvm-netconsole.service <<'EOF'
[Unit]
Description=Kernel messages to NanoKVM
Wants=network-online.target
After=network-online.target
[Service]
Type=oneshot
ExecStart=/bin/sh -c 'modprobe netconsole netconsole=+@/$$(ip route get ${address} | grep -o "dev [^ ]*" | cut -c5-),${port}@${address}/${mac}'
[Install]
WantedBy=multi-user.target
EOF
sudo systemctl daemon-reload
sudo systemctl enable --now nanokvm-netconsole
echo "<3>NanoKVM test" | sudo tee /dev/kmsg`;
