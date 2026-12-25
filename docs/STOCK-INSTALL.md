# Migrating stock Sipeed firmware to NanoKVM OS

Replaces the stock system with NanoKVM OS. The card stays in the device.
For Lite, Cube and PCIe (SG2002). A NanoKVM Pro has its
[own guide](../soc/ax630c/migration.md).

> [!WARNING]
> **The standard migration erases all files in `/data`**, including disk images.
> This applies to every package from 4.3.0 onward. The stock web page does not
> ask before it starts.
>
> To keep `/data`, use the [manual migration](#manual-migration). It needs a
> release after 5.4.0.

## Which file does what

| File in a release | Use it for | What it erases |
| --- | --- | --- |
| `nanokvm_X.Y.Z.tar.gz` | Migration from stock firmware | The stock system and **`/data`** |
| `NanoKVM-OS-vX.Y.Z-offline.tar` | [Update](UPDATES.md) of a device that already runs NanoKVM OS | Nothing: partitions and `/data` stay |
| `SD-NanoKVM-OS-vX.Y.Z.img.zip` | [New installation](INSTALL.md) with a card reader | The whole card |

## What is kept and what is lost

| Kept | Lost |
| --- | --- |
| Wi-Fi, IP address, DNS, MAC address and host name | All files in `/data`, unless you keep them with the manual migration |
| Root password, SSH keys, SSH on or off | Changes to `sshd_config`, such as another port |
| USB settings | Web users and web interface settings |
| Tailscale login | Installed programs and other files of the stock system |

The new web login is **admin / admin**. It asks for a new password, which also
becomes root's password for SSH.

## Before you start

- Copy the files you need from `/data` to another drive.
- Update the stock application to 2.5.1 or newer.
- Detach disk images in the stock web interface.
- If the computer shows the NanoKVM as a USB disk, eject it there.
- Make sure the power stays on.
- There is no way back to stock without a card reader.

The installer checks the device first. If something does not fit, it stops and
stock keeps working.

## In the stock web interface

1. Download `nanokvm_X.Y.Z.tar.gz` from a
   [release](https://github.com/dormancygrace/NanoKVM-OS/releases) that has it.
   Do not rename it.
2. Compare its checksum with `SHA256SUMS.<tag>` from the same release.
3. Open the offline update in the stock web interface and upload the file.
   **The migration starts, and `/data` will be erased.**
4. Wait. The device restarts more than once.
5. Open `https://DEVICE-IP/` and sign in.

If stock is still there, the reason is in
`/var/log/nanokvm-stock-install.log`.

## Over SSH

1. Enable SSH in the stock settings and sign in as root.
2. Download the script. Replace `vX.Y.Z` with the release you want:

   ```sh
   TAG=vX.Y.Z
   curl --fail --location --proto '=https' --proto-redir '=https' \
     "https://raw.githubusercontent.com/dormancygrace/NanoKVM-OS/${TAG}/scripts/install-stock.py" \
     -o /tmp/nanokvm-install.py
   ```

3. Check the device. This changes nothing:

   ```sh
   python3 /tmp/nanokvm-install.py --version "$TAG" --check
   ```

4. Start the migration. **This erases `/data`**:

   ```sh
   python3 /tmp/nanokvm-install.py --version "$TAG" --yes
   ```

5. Wait. The device restarts more than once, and the SSH connection closes.
6. Open `https://DEVICE-IP/` and sign in.

## Manual migration

Keep `/data`, or choose the partition sizes and settings yourself. This needs a
release after 5.4.0.

1. Do steps 1 to 3 [above](#over-ssh).
2. Start the wizard:

   ```sh
   python3 /tmp/nanokvm-install.py --version "$TAG" --manual
   ```

3. Answer its questions. Nothing is written yet.
4. Check the plan and type the confirmation. The migration starts.

With `--manual --check` the wizard stops after the plan. It prints the options
for the same migration without questions.

- Copy irreplaceable files off the card even if you keep `/data`.
- A kept `/data` cannot move or grow. The system can use only the space of the
  old system partition.
- A kept `/data` needs free space for the installer's files. The first boot
  removes them.
- New partitions are aligned to 4 MiB. Other sizes are rounded down.

### Options without the wizard

| Option | Values | Default |
| --- | --- | --- |
| `--data` | `keep` or `erase` | `erase` |
| `--root-size` | `max`, or a size from 768 MiB, such as `2048` or `4G` | 768 MiB; `max` with `--data keep` |
| `--data-size` | `max`, or a size from 96 MiB; only with `--data erase` | `max` |
| `--without` | `network`, `ssh`, `usb` or `tailscale`; can be repeated | Everything is carried over |

- Without `network`, the IP address can change and Wi-Fi is off.
- Without `ssh`, SSH is off until you turn it on in the web interface, and its
  host keys are new.

`--yes` starts at once and does not ask again, **even if it erases `/data`**:

```sh
python3 /tmp/nanokvm-install.py --version "$TAG" --data keep --yes
```

## If the device does not come back

1. Give it time. There is no network while the card is rewritten. A Cube or PCIe
   shows the step on its screen.
2. Switch the power off and on. An interrupted migration normally continues.
3. Still nothing: [recover with a card reader](STOCK-INSTALL-DETAILS.md#recover-with-a-card-reader).
   Do not format the card or restore stock before you read it.

After the migration, the [rescue system](RESCUE.md) can reinstall NanoKVM OS and
keeps `/data`. If you chose a larger system partition, the system then uses only
768 MiB of it.

## More details

[How the stock migration works](STOCK-INSTALL-DETAILS.md): exact requirements,
carried-over settings, what happens on the card, and the build.
