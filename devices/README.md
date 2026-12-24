# Devices

One directory for each model, with its description in `device.yaml`. A new model on a chip that already works is a new directory here, and nothing in the server or the web interface changes. The build puts the descriptions of a chip's models into its server; at the start the server finds out which board it is on (`board_id()` in `soc/<chip>/server/chip.cpp`) and takes that board's description. The board's device tree, and how the boot tells it from the others, stay with the chip ([SG2002](../soc/sg2002/boards/README.md)). An unknown, missing or misspelled field stops the build.

| Field | Meaning |
| --- | --- |
| `name` | The model's name in the interface |
| `soc` | The chip: a directory in [`soc/`](../soc) |
| `screen` | `oled`, or `lcd` for a colour panel with touch and a knob. A device without a screen takes `oled`: the screen is looked for at the start |
| `usb_port_power` | What feeds the USB port as a host: `none`, `board` (the board's 5 V), `shared` (the port is the power input too) or `pro` (not known) |
| `atx_by_default` | Whether ATX control is on until the user decides |
| `boards` | The board revisions, by the name `board_id()` gives |

Each board has:

| Field | Meaning |
| --- | --- |
| `version` | The revision's name in the interface |
| `monitor` | Whose monitor (EDID) profiles it takes: `alpha`, `beta`, `pcie` or `pro` ([`edid_profiles.hpp`](../server-cpp/src/video/edid_profiles.hpp)) |
| `atx` | The lines `power`, `reset`, `power_led` and `hdd_led`: the name of a line in the device tree, or `<GPIO controller>:<offset>`. Leave out a line the board does not have |

`scripts/device-boards.py <chip>` checks the descriptions and prints what the server gets.
