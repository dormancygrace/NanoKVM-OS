# NanoKVM OS documentation

For Lite, Cube and PCIe (SG2002), start with the installation guides below. For NanoKVM Pro (AX630C), see the [eMMC installer](../soc/ax630c/migration.md), [SD image](../soc/ax630c/sd-card.md) and [updates](../soc/ax630c/update.md).

## Installing and updating

- [Installing NanoKVM OS](INSTALL.md): SD image, card layout, write policy
- [Migrating stock Sipeed firmware](STOCK-INSTALL.md): replace the stock system on the same card
- [How the stock migration works](STOCK-INSTALL-DETAILS.md): requirements, recovery with a card reader, build
- [Package updates](UPDATES.md): system and application updates
- [Software packages](SOFTWARE-PACKAGE-UPDATES.md): package indexes and packages released on their own
- [Settings backup, migration and factory reset](SETTINGS-RECOVERY.md)
- [Boot chain, console and recovery](BOOT.md)
- [Rescue system](RESCUE.md)
- [Release naming](RELEASE-NAMING.md)

## Video and accelerators

- [Video and HDMI](VIDEO.md): transports, codecs, monitor profiles, MJPEG, limits, API
- [VNC](VNC.md): the picture, keyboard and mouse in a VNC viewer
- [Accelerators](ACCELERATORS.md): IVE, TPU, DWA/RGN, random numbers, CryptoDMA, small-core audio

## USB and virtual media

- [USB composition](USB-COMPOSITION.md): gadget functions, endpoint budget, host serial console
- [Internet over USB](USB-INTERNET-SHARING.md)
- [USB Serial resize bridge](USB-SERIAL.md)
- [Image transfer and ISO mounting](STORAGE-TRANSFER-SAFETY.md): browser, HTTP(S) and SMB sources
- [Network boot (netboot.xyz)](NETBOOT.md)

## Network and access

- [Network changes on trial](NETWORK-TRIAL.md)
- [Finding NanoKVMs on the network](DISCOVERY.md): the service every device announces, and the list of the others
- [Using a local NTP server by name](LOCAL-NTP.md)
- [Ethernet link mode](ETHERNET-LINK.md): fixed speed and duplex for a switch that does not negotiate
- [Ethernet interrupt coalescing](ETHERNET-RX-BATCHING.md)
- [VPN profiles](VPN.md)
- [Accounts and roles](ACCOUNTS.md): administrator, user and viewer
- [Sign-in through LDAP and OpenID Connect](EXTERNAL-SIGN-IN.md)
- [Two-factor authentication](TWO-FACTOR.md)
- [Sign-out after inactivity](IDLE-SIGNOUT.md)
- [SSH public keys](SSH-KEYS.md)

## Managing the computer

- [Overview page](OVERVIEW.md): the start page with the state of the device and a preview of the screen
- [Redfish and IPMI](BMC.md)
- [API for programs](API.md): tokens and the OpenAPI description
- [MCP client setup and configurations](MCP.md)
- [Computer sensors](HOST-SENSORS.md)
- [NanoKVM OS Agent: clipboard, files, terminal and sensors of the computer](COMPUTER-AGENT.md)
- [Computer log: what Windows and Linux report, through the agent, syslog or netconsole](COMPUTER-LOG.md)
- [CH9329 keyboard and mouse](CH9329.md)
- [KVM switches: TESmart, key sequences, buttons](KVM-SWITCHES.md)
- [XH-HK4401 KVM switch](XH-HK4401.md)
- [Serial port ownership](SERIAL-PORTS.md)
- [LLDP, SNMP and UPS](NETWORK-SERVICES.md)
- [ATX LED display](LEDS.md)
- [NanoKVM shutdown with network restart](SAFE-POWEROFF.md)
- [Event log](EVENTS.md) and [logs](LOGS.md)
- [Scheduled tasks](SCHEDULE.md) and [scripts](SCRIPTS.md)

## Building and maintaining

- [Building NanoKVM OS](BUILD.md)
- [Component build profiles](COMPONENT-BUILD-PROFILES.md)
- [Dependency maintenance](DEPENDENCY-UPDATES.md)
- [Third-party software](THIRD-PARTY.md) and [source distribution](DISTRIBUTION.md)
