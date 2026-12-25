# Parts

What devices with different chips share. A directory of [`soc/`](../soc) takes files from here, never from the directory of another chip; `scripts/check-chip-names.py` checks this in CI.

| Directory | Contents |
| --- | --- |
| `aic8800/` | The AIC8800 Wi-Fi: patches for the driver source `platform/sources.lock` pins, `wifi-driver`, which loads it at the start, and the list of its cards |
| `capture/` | What the capture library of every chip gives the server and `kvm_system`: its functions (`kvm_vision.h`) and the state of the picture (`vi_state_shared`) |
| `edid/` | The monitor profiles: the stock EDID and the scripts that make the others from it. `platform/build-edid.sh` runs them |
| `kvm_system/` | The board service: the screen, the buttons and the state of the device. A colour panel comes from the chip (`soc/ax630c/display`) |
| `models/` | What the OCR and Screen Watch models of every chip are made from, and the choice of the reading language (`ocr-script.hpp`) |
| `panel/` | The screensavers of a colour panel: their settings and the file that holds them, for the server and `kvm_system` |
| `usb-audio-capture/` | The helper that records and plays sound over USB |
