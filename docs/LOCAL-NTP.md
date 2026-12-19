# Using a local NTP server by name

You can use a short name for an NTP server on your network. If local DNS
does not resolve the name, sign in to NanoKVM over SSH and add a line to
its `/etc/hosts` file with the server's IP address and the name you want
to use.

```text
192.168.1.10 ntp-lan
```

Replace `192.168.1.10` with your NTP server's address. In
**Settings > System > Date & time**, enter `ntp-lan` in **NTP servers**
and save. To check which server NanoKVM is using, run `chronyc -N sources`
over SSH. Chrony marks the selected time source with `^*`.

Custom entries in `/etc/hosts` survive reboots and in-place package
updates. Choose a name distinct from the NanoKVM's own hostname. Changing
the device hostname updates matching names in `/etc/hosts`.
