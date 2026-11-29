# Updating the first 5.0.0-beta to Stable

The updater in **5.0.0-beta** uses the original 4.x package URLs. To move an
installation of that particular preview to 5.x Stable, copy this directory
from the **5.0.1 source archive** to the device and run the following as root
over SSH after 5.0.1 is available in the Stable package repository.

```sh
sh upgrade.sh
```

The script checks the installed version, verifies the Stable APK index with
the device's installed signing keys, and checks the selected version of every
core package. It preserves installed add-ons and settings. When the command
reports success, reboot to load the new kernel. If it stops before the
install completes, correct the reported error and rerun the command. If APK
recorded the Stable release but flagged incomplete packages, the script
verifies the selected Stable channel and reinstalls only those core packages
from the same signed release.

Devices on 4.x can install **4.3.2** first and then select **Stable** in
**Settings → System → Updates**. Subsequent 5.x releases use the normal update
controls.
