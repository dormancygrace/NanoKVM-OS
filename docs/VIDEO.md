# Video and HDMI settings

## Transports and defaults

A fresh browser uses the **device transport**, which is **H.265 Direct** over HTTPS until an administrator chooses another. Browser preferences that already exist are kept. A browser without secure WebCodecs falls back to WebRTC, then to MJPEG when WebRTC is unavailable. H.265 falls back to H.264 when the browser cannot decode it over the chosen transport. H.265 is available over Direct and WebRTC.

**H.265 over Direct without WebCodecs.** Some browsers play H.265 in a video element but not with WebCodecs, Firefox among them. There the page wraps the same Direct stream into MP4 fragments, without re-encoding, and plays it through Media Source Extensions. The video element keeps a few pictures ahead, so the delay is some tens of milliseconds higher than with WebCodecs; it plays 5 % faster while it is behind and jumps to a new key frame when it is far behind. **Settings → Video** says so under the codec, and the choice between smooth and immediate playback does not apply. A browser that never chose a codec takes H.264 there as long as the device has no codec selected. Screenshots, recording and the renderers work as with WebRTC.

The device transport (`/kvmapp/kvm/transport`: `direct`, `webrtc` or `mjpeg`) is the transport an administrator last applied in **Settings → Video** or the quick video menu. A browser that has never chosen a transport of its own opens the video with it. Browsers that chose different transports can watch at the same time: each transport is one more subscriber of the same encoder, and only a different codec is refused. When an administrator's browser plays another transport than the device's, the video settings offer to make it the device transport. The RustDesk add-on does not use the device transport: it accepts a WebRTC connection whenever the client offers one, and TCP or relay otherwise.

The quick video menu shows the measured stream size, frame rate and bitrate. Its Mode, Bitrate and Transport rows change those settings. Browser scale and a link to **Settings → Video** are also there.

### Delay by stage

**Delay by stage** in the video menu shows over the picture where the delay between the computer and this screen comes from, renewed every second and kept per browser. It is there for Direct and WebRTC, not for MJPEG. The slowest stage has another colour.

| Stage | What it covers | Where it is measured |
|---|---|---|
| Capture | from the captured picture in memory until the encoder has it: scaling, and waiting for the next read | the capture's timestamp of the picture, on the device |
| Encoding | in the encoder until the device has taken the result | on the device |
| Network | Direct: from the device having the encoded picture until the page has it, waiting in the device's queue included. WebRTC: half the round trip | Direct: the picture's timestamp against the device's clock, which the page asks for once a second. WebRTC: the browser's statistics |
| Decoding | in the browser's decoder | in the page |
| Buffer, display | with Media Source Extensions: from the picture reaching the video element until it is shown, decoding included. Otherwise from the decoded picture until it is drawn: smooth playback of Direct, the jitter buffer of WebRTC | in the page |

A stage without a measurement shows a dash and the total says that it covers the measured part. The computer's own drawing, the HDMI link and the monitor in front of the viewer are not in it. The page compares its clock with the device's through the fastest of the last ten answers, so Direct's network time is off by half that round trip at most. Below the stages are the rates sent and shown, the bit rate, the round trip and, for WebRTC, the packets lost.

## Video modes and bitrate

A video mode combines the monitor resolution and the stream frame rate. The page separates the shared picture settings from this browser's transport and playback settings. An unavailable choice says why: hardware, memory, permission or browser. A resolution that the booted video memory cannot capture says so (see [Video memory](#video-memory)).

The **bitrate** is a ceiling for motion: Auto, or a number from 1 to 20 Mbit/s. Auto is the default, also on a device updated from a version without it, whatever number it had: it sends up to 20 Mbit/s, which keeps QHD@60 sharp in motion, and, on SG2002 devices, lowers the rate while the viewers' connections cannot carry it (below). A chosen number is the stream's rate whoever watches and is never lowered; 3 Mbit/s suits remote and mobile connections. A still desktop sends much less than the ceiling.

**Slow connections on SG2002.** With the Auto bitrate, when no H.264/H.265 viewer takes the stream cleanly and one loses pictures because its connection cannot carry it (for two seconds running, every viewer loses at least 2 % of a second's pictures and one at least 15 %), the device lowers the bit rate by a quarter, down to 1 Mbit/s, and raises it by half again after eight seconds in which some viewer keeps up, for a minute no higher than just below the rate that was too much. Each step takes effect at an IDR. Video settings and the video menu show the lowered rate ("held at 8.2 Mbit/s: slow connection"); the setting itself does not change, and a new session starts at the setting. A Direct or RTSP viewer loses the pictures the device drops for it; for a WebRTC viewer the share of the packets its browser asked to be sent again (RTCP NACK, each packet once) counts as that share of the pictures. Packets can also queue on a slow link without being lost. If two consecutive browser reports show a round trip at least 250 ms above the recent minimum and the delay is not clearly falling, the server counts that viewer as losing a quarter of the pictures. It tracks the minimum over the current and previous 30-second windows. For two seconds after a step down the device sends no packet again to WebRTC viewers: on a link narrower than the stream the repeats would keep it full at any rate, and the step's IDR needs none of the earlier packets. RustDesk viewers count as keeping up, and one viewer that loses nothing keeps the setting for everyone: a slow viewer beside it gets fewer pictures instead. Viewers sharing one slow link all lose some pictures, so the rate comes down for them. A viewer that drops again within three seconds of an IDR asks for the next one later, doubling up to every eight seconds, so its IDRs do not crowd the stream of the others. Below about 4–5 Mbit/s at 1440p60, and below about 6 Mbit/s for H.264 at 1080p90 with much motion, the encoder may send more than the lowered rate.

The encoder applies its rate-control limits before capture starts and uses NormalP, with a keyframe when a viewer asks for one and at least every ten seconds. There are no GOP or SmartP settings. H.264 uses the Main profile. A WebRTC viewer whose browser offers no Main agrees on High if it offers that, else on a Baseline payload (Firefox), else on Constrained High; the offered profile is read as RFC 6184 defines it, constraint bits included, and a Constrained High viewer gets the Constrained Baseline stream because the encoder's High stream does not carry the constraint flags. The stream is the lowest profile among its viewers: Constrained Baseline for every viewer while one needs it, High only while every viewer agreed on High, and it starts again with a keyframe at each change. A viewer that joins a stream above its profile gets nothing of that stream, and the others keep it, until the keyframe of the new one. Native encoder diagnostics go to the application log.

## HDMI receivers

NanoKVM boards use one of three Lontium HDMI-to-CSI receivers: **LT6911C**, **LT6911D** or **LT6911UXC**. The board model selects the register protocol. The receiver runs its own MCU firmware; NanoKVM OS does not install or change it.

**Signal detection.** The detector reads the receiver over I2C when the receiver's interrupt line (GPIOE1) signals a change, so a healthy, unchanged input causes no periodic reads. If the interrupt line is unavailable, the detector logs it, polls once per second and tries to get the line back every 5 seconds. Fresh VI faults (no input frames, CSI size mismatch) also trigger a read, so a missed interrupt is recovered. An I2C error keeps the last valid geometry. Video does not pass through I2C, so after three failed reads in a row the signal follows the frames that VI receives, checked every 3 seconds: a working picture stays, and a lost one is reported within a few seconds. Three reads in a row that find the receiver not ready withdraw the signal. A confirmed disconnect is immediate. Failed reads are retried once per second.

**PCIe receiver recovery.** In automatic detection mode, three consecutive I2C transfer failures trigger a one-second reset. Three more failures trigger a four-second reset followed by four seconds without bus access. A new cycle waits at least a minute after the last reset attempt, and while VI still receives frames a cycle that did not help is not repeated, because each reset interrupts the picture. A missing HDMI signal, a busy receiver or a receiver still starting up does not trigger a reset. Recovery shares the EDID lock and skips disabled capture. The next supported input restarts capture even at the previous resolution.

**Quiet window after reset.** After the receiver is released from reset it must see no I2C until it has loaded its firmware: 2.5 s for the LT6911C and LT6911D, 250 ms for the LT6911UXC (1 s at service start). Until then the detector reports the input as settling. This is a minimum, not a promise that the receiver has locked to the source.

**Diagnostics.** On changes, the detector logs the receiver's identity, firmware bytes and HDMI/CSI timings to the application log. The fields available differ by receiver. Diagnostics are read-only and never change the capture geometry or the signal state.

Register maps: [Rockchip C](https://github.com/rockchip-linux/kernel/blob/e81982d9e242815c9ce1b1e3f2db2ce7450c94d4/drivers/media/i2c/lt6911c.c), [Comet C](https://github.com/macpit/glkvm-rm1pe-kernel/blob/d38a0af2fee3ae49542c21149e896a45a271096a/patches/0004-lt6911c-hdmi-capture-and-cold-lock.patch), [Espressif D](https://github.com/espressif/esp-video-components/blob/b413578f9186a814f7df2bd04442e796c978fae3/esp_cam_sensor/sensors/lt6911/lt6911.c), [Rockchip UXC](https://github.com/rockchip-linux/kernel/blob/470f9dccbdc42e7b8a824d0a5c5640a10e9457d2/drivers/media/i2c/lt6911uxc.h), [ZHAW UXC](https://github.com/InES-HPMM/Lontium_lt6911uxc/blob/c6a314423d1209df82a7c669f45ae7a765601715/source/lt6911uxc_regs_zhaw.h).

## Monitor profiles

The monitor profile advertises a preferred mode and lower fallbacks through EDID. The landscape profiles prefer 3840×2160, 2560×1440, 1920×1080 or 1280×720; the [portrait profiles](#portrait) are in the same list. A saved 1296×2304 portrait profile is replaced by 1440×2560 (1080×1920 when the device codec is H.264) on the next start.

Each profile is single-rate: at or above its own resolution it lists only its preferred timing (1920×1080 at 75 Hz lists no other 1080p, 1080i or 1440p timing). Windows GPU drivers can ignore the preferred timing and output another listed mode at that resolution, such as 1080p50 or 2560×1440 at 50 Hz. Lower-resolution fallbacks (VGA, 800×600, 720p, and 1024×768 or 1280×1024 where lower than the profile) stay, so a source that cannot drive the chosen timing falls back to a lower resolution; choose a slower profile to get the larger one back. The source may still choose any other supported resolution.

Changing a profile briefly reconnects HDMI. Which profiles are offered, and how a new one takes effect, depends on the receiver and the board:

| Receiver | Profiles | PCIe | Cube / Lite |
|---|---|---|---|
| LT6911UXC | all | applied at once (receiver reset) | applied at once (EDID memory and software replug) |
| LT6911D | all | applied at once | applied at once (software replug) |
| LT6911C | Cube / Lite: 720p and 1080p at 60 Hz, plus the slow wide sizes below | stock EDID; programming unsupported | power cycle after each write |

On a Cube or Lite with an LT6911C or LT6911UXC and no recorded profile hash, Video settings reports an unrecorded receiver profile (`stockProfile` in `/api/vm/video/capabilities`) instead of guessing a size and rate. That is the stock EDID or one written without a recorded hash.

**LT6911D on a Cube or Lite.** These boards have no receiver reset line, and while the EDID tool holds register access the receiver firmware ignores input events, so a mode change during the write would be missed. After a flash write the firmware reconnects the source by itself about 1.5 s after register access ends, and the source reads the new EDID, but the receiver can keep measuring the previous mode (seen going from 2560×1440 to 1920×1080). `nanokvm_update_edid` therefore follows the write with a software replug: 3 s after releasing register access, when the firmware's own reconnect is over, it drops HPD and the input termination until the receiver has lost the source's signal (about 0.65 s), at least 2 s and at most 6 s, and restores them, so the source reads the EDID again and the firmware measures the mode it sends. The receiver's input size is read from its page `0xE0` telemetry (`0xE08C`, `0xE08E`), which needs no register access.

**LT6911UXC on a Cube or Lite.** The receiver firmware copies the EDID from its flash into an EDID memory only when it starts, and the source reads that memory, so a flash write alone reaches the source only after a power cycle. After writing and verifying the flash, `nanokvm_update_edid` drops HPD (`0xB000` bit 0), writes the EDID memory (`0xB00B` bit 2 cleared, then `0xB00A` = byte index and `0xB0B0` = byte, 256 times; `0xB00B` restored) and reads it back, with register access held open throughout (once it closes, the firmware drives HPD again). HPD stays low until the receiver has lost the source's signal, at least 2 s and at most 6 s, and is then raised: the source reads the new EDID. When the flash already holds the requested EDID, the memory is compared too and rewritten only when it differs; a memory that does not read as an EDID is not written. `/var/lib/nanokvm/device/monitor_edid_memory_pending` holds `0xB00B` as found and is written (whole, through a temporary file and a rename) before `0xB00B` is first changed. In its `read` phase only the memory was read: a run cut short then leaves `0xB00B` to be restored by the next run, which checks the receiver as usual. Once that check has passed and before HPD goes low, it moves to its `write` phase: a run cut short (killed, a failed register write) or one whose source kept its link leaves it, and the next run restores `0xB00B`, rewrites the memory and replugs even when the memory is then not a valid EDID or already matches. It is removed when the run ends with the receiver in a known state. If this fails after the flash write, the server keeps the power-cycle reminder, records the profile the flash now holds, and retries at the next start and at the next write of a profile. A device updated from a release that asked for a power cycle, with the reminder still shown, gets its flash EDID applied the same way at the next start (`nanokvm_update_edid --apply-installed`).

After either replug the tool waits up to 6 s for the source to return and prints when the link dropped and the input size the receiver then measures (`0x85EA`, `0x85F0` on an LT6911UXC), or that there was no input before or after. A source that stays away is reported, not treated as a failure. A source that had a signal and kept it while HPD was low, or an input that cannot be read, fails the run, since the source may keep the old EDID: the reconnect stays pending (on an LT6911D `/var/lib/nanokvm/device/monitor_edid_replug_pending`). The next server start, or the next request for the same profile, runs the tool again, which completes the reconnect without rewriting the flash.

**Receiver checks at start.** A Cube or Lite receiver keeps its EDID in flash across reinstalls. A fresh installation on a Cube or Lite with an LT6911UXC requests the 60 Hz profile once the receiver is identified, even if a previous card left it at 90 Hz. On the first start of a Cube with an LT6911C, the server reads it once; if it advertises a mode beyond 720p/1080p at 60 Hz, it programs the saved 60 Hz profile and asks for a power cycle. On a PCIe board with an LT6911UXC or LT6911D, and on a Cube or Lite with an LT6911D, the server reads the receiver on the first boot after an installation or system update and programs the saved profile again when the receiver holds another EDID; on PCIe this resets the receiver and delays the first frames by about 1.25 s. `/var/lib/nanokvm/device/monitor_edid_verified` records the profile and system version last confirmed. A profile deferred by a video-memory switch is applied after the new image boots; a failed write is retried on the next server start.

### A display on the HDMI output

On a NanoKVM Pro the HDMI splitter joins the EDID of a display on the HDMI output with the profile, so the computer gets only the modes both take: with a 60 Hz television there, a 50 Hz profile offers no 50 Hz mode (reported for an LT6911D Desk with a Sony KDL-32V4240). Unplug the display, or turn off **Settings → Video → HDMI output** (`/etc/nkos/hdmi_output_disable`, `POST /api/vm/hdmi/output` with `{"enabled": false}`, administrators). Switching it restarts the splitter: the computer loses the monitor for a few seconds and reads the modes anew.

With the output off the display can still get a signal, in a mode it may not support, so the switch does not hide the picture. In the same report the television kept showing 1280×720 at 50 Hz with the output off and lost it only when the HDMI input was unplugged and plugged in again. After that the source, a Google TV Streamer, sent no picture for at least 20 s and had to be woken with its remote. Whether it also sleeps after this with the output on was not tested.

### Portrait

Every aspect ratio except 8:9, which is upright as it is, has portrait profiles: its landscape sizes turned upright.

| Aspect ratio | Portrait profiles (`portraitResolution`) |
|---|---|
| 16:9 | 720×1280 (1280), 1080×1920 (1920), 1440×2560 (2560) |
| 16:10 | 1050×1680 (1050), 1200×1920 (1200), 1600×2560 (1600) |
| 21:9 | 1080×2560 (1080), 1440×3440 (1440) |

The id is the height of a 9:16 profile and the width of the others. A size of up to 1920 lines works with every codec and transport; a taller one needs H.265, over Direct or WebRTC, or H.264 with a lower stream resolution. The box of the stream resolution stands upright for a portrait input. 3840×2160 has no portrait counterpart: 2160×3840 at 30 Hz needs a pixel clock of 271 MHz, and the receivers take 270 MHz.

On a NanoKVM Pro the taller sizes work with every codec too. It does not offer 1050×1680: its encoders take widths in steps of 4.

### 16:10, 21:9 and 8:9

An LT6911UXC or LT6911D also offers 1680×1050, 1920×1200 and 2560×1600 (16:10), 2560×1080 and 3440×1440 (21:9), and 1280×1440 and 2560×2880 (8:9: half of a QHD screen, for a remote screen that fits beside other windows without scaling, and two QHD screens one above the other). On a Cube or Lite, both receivers reconnect the HDMI source in software.

On a Cube or Lite with an LT6911C, three experimental profiles fit within its 148.5 MHz pixel clock limit. They are 1680×1050 at 60 Hz, 1920×1200 at 50 Hz and 2560×1080 at 30 Hz (`slow_wider_rates`). Power cycle the device after writing a profile to this receiver.

**Settings → Video → Aspect ratio** picks the ratio, then **Resolution** the size, landscape or portrait. The default is 16:9, and the quick video menu lists the sizes of the current ratio. Each profile uses CVT reduced blanking with the 800×600 fallback, plus only those stock established and standard timings smaller than the profile in both directions, because a GPU otherwise outputs a mode as wide or as tall instead of the preferred one (`parts/edid/build-wide-monitor-edids.py`). A saved 16:10, 21:9 or 8:9 profile that the receiver does not take reads as Auto in both screen APIs.

The `monitor` setting (`/etc/nkos/monitor_resolution`, the API's `monitor`) holds a profile id: the height of a 16:9 or 16:10 profile, or the width of a 21:9 one and of 1280×1440 (2560 is 2560×1080, 3440 is 3440×1440, 1280 is 1280×1440); 2880 is 2560×2880. 1280×1440 needs the QHD video memory although it has fewer pixels than 1920×1080: the capture takes more than 1080 lines only with it. `/api/vm/video/capabilities` lists each mode's `id`, size and `aspect`.

Capture and encoder throughput set the top rates: 2560×1600 at up to 50 Hz and 3440×1440 at up to 40 Hz. 3440×1440 is H.265 only, because H.264 and MJPEG stop at 2560 pixels wide. 2560×2880 runs at 30 Hz with the UHD video memory and is H.265 only as well: H.264 encodes at most 1920 lines, MJPEG a long side of at most 2560.

### Monitor identity

Every profile identifies the monitor as NanoKVM's: manufacturer ID `SPD`, product code 0x3301, monitor name `NanoKVM`, and a serial number of its own per profile (number and text, such as `NKVM1080-90`).

**Settings → Video → Monitor identity** replaces those fields for a computer that should see another monitor: the three-letter PNP manufacturer ID, the product code, the monitor name (at most 13 printable ASCII characters), the week and year of manufacture, and optionally a fixed serial number with its text. The fields can be typed, or taken from a monitor's EDID file (binary, as `/sys/class/drm/*/edid` or CRU saves it, or a text hex dump such as Monitor Asset Manager's); the browser reads the file and uses only the identity. The modes stay the profile's, so software that reads the whole EDID can still recognise a NanoKVM by its short mode list.

Without a fixed serial number each profile keeps its own, and the serial text becomes that number in decimal: Windows remembers the display mode per monitor identity, so distinct serials keep a mode chosen under one rate profile from returning after a switch to another. A fixed serial number lets a headless workstation see its usual monitor, at the cost of that behaviour.

The server writes the identity into the base block of the profile it programs (through `/run/nanokvm-monitor-edid.bin`) and records the hash of what it wrote (`server-cpp/src/video/monitor.cpp`). The identity is saved in `/etc/nkos/monitor_identity` only after a successful write and applies to every later profile change. Restoring NanoKVM's identity deletes the file and writes the profile as shipped. Like any EDID write, it briefly reconnects HDMI, and a Cube or Lite with an LT6911C needs a power cycle afterwards.

### Refresh follows the frame rate

When video settings are applied, the monitor uses the slowest refresh rate of its profile that is not below the stream frame rate:

| Profile | Refresh rates (Hz) |
|---|---|
| 1280×720, 720×1280 | 120, 60, 50, 30 |
| 1920×1080, 1080×1920 | 90, 75, 60, 50, 30 |
| 2560×1440 | 60, 50, 40, 30 |
| 1440×2560 | 60, 50, 30 |
| 3840×2160 | 30 |
| 1680×1050, 1920×1200, 2560×1080, 1280×1440, 1050×1680, 1200×1920, 1080×2560 | 60, 50, 30 |
| 2560×1600, 1600×2560 | 50, 30 |
| 3440×1440, 1440×3440 | 40, 30 |
| 2560×2880 | 30 |

A 30 fps stream therefore makes the computer render and send 30 frames per second instead of 90. Changing the frame rate through the single-setting API also resynchronizes the EDID, when a different timing results.

Fresh installations start at 60 fps. Selecting 1280×720 or 1920×1080 in either video menu also starts at 60 Hz. Higher rates remain available in Settings. An upgrade preserves the saved stream rate. The 50 Hz timings of 720p and 1080p came after 6.0.1: with a saved stream rate of 31–50 fps, the first start of a release that has them moves such a monitor from 60 to 50 Hz (on a Cube or Lite with an LT6911UXC, the next EDID write does). On a Cube or Lite with an LT6911UXC, an older 60 fps stream can keep its 90 Hz monitor profile until the next EDID write. Reselecting the frame rate, changing the monitor name or size, or repairing the RGB range at startup writes the profile for the saved stream rate.

On a Cube or Lite with an LT6911C, an EDID write requires confirmation (`confirmPowerCycle` in either API) and a physical power cycle after it; rebooting in software is insufficient. The LT6911C keeps its fixed 60 Hz HD and Full HD profiles.

When the input is faster than the stream (an unchanged monitor, or a source that ignores the preferred mode), the VPSS drops the surplus input frames before converting them.

Capture follows the actual HDMI dimensions when the BIOS, bootloader or operating system changes modes; no EDID rewrite is needed. The page shows the input size and its measured refresh rate, the encoded size and the measured server frame rate (not the browser's presentation rate), and the monitor profile with its refresh rate.

### Automatic

**Automatic** is 1920×1080 at up to 90 Hz on LT6911UXC and LT6911D; 2560×1440 and 3840×2160 are explicit choices. It has two parts:

- *The static profile* is `NanoKVM-monitor-auto.bin`, installed as `NanoKVM-final-video-profiles.bin` and identical to `NanoKVM-monitor-1080-90.bin`: 1920×1080 at 90 Hz (CVT reduced blanking) plus the lower modes. The server uses it only when a rate profile file is missing.
- *The runtime selection* applies when video settings are applied with a frame rate, or when the monitor setting changes. Automatic then uses the same files as an explicit 1920×1080 setting, `NanoKVM-monitor-1080-<hz>.bin` with the slowest rate not below the stream rate: 90 Hz for 76 fps and up (including 100 and 120), 75 Hz for 61–75, 60 Hz for 51–60, 50 Hz for 31–50 and 30 Hz up to 30. At 60 fps the computer is offered 1080p60 alone.

A computer that cannot drive the offered timing (a 60 Hz-only source at a selected 90 fps) falls to a lower resolution such as 720p, because nothing else at 1080 is listed. Lower the stream frame rate so that Automatic selects a slower profile (60 fps gives 1080p60), or choose a slower explicit profile. Neither profile carries a 1080p60 fallback, because a GPU driver that ignores the preferred timing would then output 60 Hz instead of 90 Hz. Automatic follows no feedback from the source.

## Stream resolution

**Same as input** uses the actual source dimensions. **Up to 2160p / 1440p / 1080p / 720p / 600p** fits the source within that bounding box, keeps the aspect ratio and never enlarges a smaller image. NV21 dimensions are rounded down to even pixels. Every size up to 2160p fits the video memory.

## Video memory

Every boot image has the same video memory: one reusable CMA region of 144 MiB. Linux uses the idle part of the region for movable memory (page cache, programs, zram) and migrates it away when video allocates; outside the region about 90 MiB stay for unmovable kernel memory. MemTotal on a NanoKVM PCIe is 235 MiB, and every resolution up to 3840×2160 fits without a restart. **Settings → Memory** shows the size of the region.

The largest video use is about 103 MiB, for 3840×2160 with H.265; the region leaves room for the encoder's buffers to be allocated even when its pages are full of page cache.

When memory runs out, an allocation fails rather than showing as use: the encoder refuses the frame, the channel is recreated, the log says "video memory exhausted", and video resumes once memory is free.

After a kernel update and before the restart, the device still runs on the fixed video carveout of its earlier image (40, 56 or 104 MiB) and refuses what that carveout cannot capture; the capture status asks for the restart. A monitor profile saved for more memory is lowered when the server starts on such an image.

zram is on by default. **Auto** is half of the memory Linux keeps while 2160p capture holds its buffers: MemTotal outside the region plus what 2160p leaves of the region, 65 MiB on a NanoKVM PCIe. Devices with their own setting in `/etc/nkos/memory.conf` keep it.

## MJPEG: changed tiles only

The web page opens `GET /api/stream/mjpeg/tiles` (a WebSocket) and draws on a canvas. The server sends only the 128×128 tiles that changed since the previous message, each a JPEG, and nothing while the screen is still.

- **Finding changes.** The IVE compares each captured frame with a kept copy in 16×16 blocks (SAD, see [Accelerators](ACCELERATORS.md#ive)). Each read compares every other row of both planes, even rows on one read and odd rows on the next: luma for brightness, chroma for a colour change at equal brightness. A change one pixel row high is sent at most one frame later; anything taller at once. A tile is sent when it covers a changed block; tiles of the last column and row move inward and overlap their neighbours. The kept copy takes only what was sent.
- **Encoding.** A tile is a region of the captured frame handed to the JPEG encoder in place, without a copy, on a JPEG channel of its own. Whole pictures use another channel.
- **Whole pictures** go to a new viewer, after a failure, to a viewer that fell behind (8 queued messages), every 5 s, and when more than 24 tiles changed.
- **Message** (little-endian): `u8 version (1)`, `u8 flags (1: whole picture)`, `u16 count`, `u16 width`, `u16 height`, then `count` records `{u16 x, u16 y, u16 w, u16 h, u32 bytes}`, then the JPEGs in order (`kvm_vision.h`). The browser decodes the tiles of a message together and draws messages in order.
- **Fallbacks.** With a classic MJPEG viewer connected, every read is a whole JPEG and tiled viewers get it as a whole-picture message. Without a change map, tiled viewers get whole pictures, sent only when they differ: without the IVE driver fix (osdrv patch 0020, the `timeout_ms` parameter of `cv181x_ive`), for inputs wider or taller than 1920, a width that is not a multiple of 16, or a copied frame. The browser uses tiles where `stream.mjpeg.tiles` in the capabilities says the server sends them, and the classic stream otherwise.
- **Pace.** A picture is read when a viewer will take it: nothing is queued for it, and the message it is writing is due to end within one capture tick plus the usual read time, by its usual write time. A picture read sooner would wait behind the write and be replaced by the next one. A tick with no such viewer counts as busy for the adaptive quality, so on a slow link the quality steps down, for whole pictures as for changed tiles.
- **Memory.** The kept planes (4 MiB at 1080p with 4:2:2, 3 MiB with 4:2:0) and the two JPEG channels are freed when the last MJPEG viewer leaves.
- **Hidden tab.** A browser tab hidden for 5 s closes its MJPEG stream, tiled or classic, unless it is recording, and opens it again as soon as it is shown, starting with a whole picture; without other viewers the device stops reading and encoding JPEGs at once and parks the capture outputs 20 s later. A Direct viewer does the same: it closes its video connection after 5 s, keeps the last picture, and starts with a key frame when the tab is shown. A WebRTC viewer in a hidden tab keeps its connection, with its audio, and asks the device after 5 s to send it no video, unless it is recording: it is then no viewer (the encoder stops with the last one), and it joins again with a key frame when the tab is shown.
- **Encoder faults.** A tile whose stream never comes is retired by destroying its channel; every later read retries a destroy that failed.

Effect at 1920×1080 and 60 Hz, one viewer, a running stopwatch on screen:

| | Classic MJPEG | Tiles |
|---|---|---|
| Frames per second | 47 | 55 |
| Sent | 40.4 Mbit/s | 2.9 Mbit/s |
| Device CPU busy | 88 % | 40–44 % |

A tiled read takes about 10 ms at 1080p, most of it the IVE map while the CPU sleeps, plus about 0.7 ms per tile. Scrolling or a video changes most tiles and falls back to whole pictures at the classic rate.

Classic and tiled MJPEG share one JPEG capture, regardless of viewer count. While H.264 or H.265 is active, JPEG uses its own full-range 4:2:0 VPSS output. Its encode can overlap the video encode.

## Frame rate and codec limits

The frame rate is capped by the larger of the input and the encoded size, in either orientation: up to 1280×720 at 120 fps, up to 1920×1088 at 100 fps, up to 2560×1440 at 60 fps, larger sizes at 30 fps. With the video overclock the encoder sustains about 250 million pixels per second: 3840×2160 at 30 and 2560×1440 at 60 fps. At 1920×1080 a fixed per-frame cost limits it to about 109 fps, so the 1080p monitor is offered at up to 90 Hz. The server and the native capture library use one table (`server-cpp/src/video/screen.cpp`, `kvm_mmf/include/internal/capture_rate.hpp`). The saved request is kept across source changes and restored when the source allows it again. Settings show the delivered rate when it is below the request.

**MJPEG** is unavailable while a side of the HDMI input is longer than 2560 pixels (3840×2160, 3440×1440, 1440×3440), whatever the stream limit: next to a 4K stream the JPEG channel wedges the hardware encoder until reboot, and with the stream limited to 1440p it produces no frames. The MJPEG stream, MCP and screenshots, and selecting MJPEG are refused with a message, and `stream.mjpeg` in the capabilities is unavailable with the reason `mjpeg-4k`. Use H.265, or H.264 with a stream resolution of 1440p or lower.

**H.264** encodes pictures up to 2560×1440, and 1080×1920 in portrait: a long side of at most 2560 and a height of at most 1920, after the stream resolution. At 3840×2160 the H.264 encoder writes corrupted blocks into the stream (white blocks where the picture changes); the vendor gives 2880×1620 as its largest frame. A 4K input therefore needs H.265, or H.264 with a stream resolution of 1440p or lower (encoded as 2560×1440). A portrait taller than 1920 lines, such as 1440×2560, needs H.265, or H.264 with a stream resolution of 1080p or lower (encoded as 1080×1920). A larger picture is refused for H.264 with a message: a viewer or RustDesk client asking for H.264, selecting H.264 as the device codec, and the native capture library itself. The video settings switch such a resolution to H.265 and mark H.264 unavailable with the reason `h264-4k` (`portrait` for a portrait picture).

## API

- `GET /api/vm/video/capabilities` lists every monitor mode with its refresh rates, the portrait profiles with their size, aspect ratio and the codecs and transports they need, the stream limits, the frame-rate table, the input size and rate, the codecs per transport, the codecs each monitor mode can be encoded with at the Auto stream limit (`codecs`: H.265 only for 3840×2160), MJPEG and H.264 availability for the current input and stream limit (`stream.mjpeg`, `stream.h264` with its size limits), the device transport (`stream.transport`), the monitor identity the profiles carry (`monitor.identity`, null for NanoKVM's own) and the size of the video memory (`videoMemoryMiB`). Unavailable entries carry a reason: `video-memory` (a size the booted video memory cannot capture, before the restart after a kernel update), `receiver`, `mjpeg-4k` or `h264-4k`.
- `mjpegChromaSelectable` in the capabilities response tells clients whether to offer a JPEG sampling choice. On the [NanoKVM Pro](../soc/ax630c/README.md#server), VIN captures YUYV 4:2:2 and JENC produces JPEG 4:2:0. The server treats old 422 preferences as 420 and rejects requests to set 422.
- `POST /api/vm/video` (administrators) applies several settings together: `type`, `quality` (MJPEG), `bitRate` (kbit/s, 0 for Auto), `mjpegChroma`, `height`, `fps`, `portraitResolution`, `portrait`, `monitor`, `monitorIdentity` (`custom: false` restores NanoKVM's identity; otherwise `custom: true` with `manufacturer`, `productCode`, `name`, `serialNumber` (null: each profile's own), `serialText`, `week` and `year`), `confirmPowerCycle`. Every setting is validated before any is applied; the EDID is written at most once, last, and follows `fps`. It returns the new capabilities.
- `GET /api/stream/timing` (viewers too) gives the H.264/H.265 stream of the last second: `active`, `captureMs` and `encodeMs` (averages; null or absent when unknown), `fps` and `kbps`.
- `GET/POST /api/vm/screen` handle single settings; GOP and SmartP are not accepted. `bitrate` takes a number in kbit/s or 0 for Auto (`quality` above 100 still sets the bit rate); the device keeps it in `/kvmapp/kvm/bitrate`, apart from the MJPEG quality in `/kvmapp/kvm/qlty`, so that neither replaces the other. GET reports `bitRate` (the ceiling, 20000 under Auto), `bitRateAuto` and `bitRateCap` (the lowered rate, 0 when none), and the measured rates, each a moving average over five seconds: `measuredFps` for the main stream (H.264/H.265 while it runs, else MJPEG; `/run/nanokvm/now_fps`, as the OLED shows it), `mjpegMeasuredFps` for MJPEG alone (`/run/nanokvm/mjpeg_fps`) and `measuredKbps` for the H.264/H.265 bit rate. `transport` is the device transport and `codec` the device codec (the selected one, else the running stream's, empty with neither). The input size is 0 without an HDMI signal, the encoded sizes are 0 while the stream does not run. The video menus show the rate of the transport the browser plays.

## Advanced settings

Direct playback (lowest latency by default, or smooth), JPEG colour sampling, frame-change detection and HDMI recovery are in Video settings. MJPEG adapts quality to how fast viewers take frames, and recovers up to the selected quality ceiling. Opening the menu or page reads the device settings rather than overwriting them from browser storage.

## USB camera

A USB camera plugged into the device has a page of its own. It shows the picture as the camera sends it; **Mirror** turns it in that browser only, and is not offered while the camera's [watermark](#watermark) is on, as it would turn the watermark too.

The page offers the camera's standard UVC controls and, for the cameras the device knows, the settings a camera otherwise exposes only to its maker's software (controls of the maker's UVC extension unit). For an Anker PowerConf C200 these are **Field of view** (65°, 78° or 95°), **Horizontal flip**, **Anti-flicker** (off, 50 Hz or 60 Hz), **Microphone pickup** (360° or 90°) and **Optimize brightness on** and **off** (two buttons: the camera does not report which is set; it is off after a factory reset). The camera keeps them, also for other computers. It takes the field of view, the flip and anti-flicker only while it sends a picture, so the device refuses them while nothing shows the camera. The field of view is a zoom preset (95° is zoom 100, 78° is 175, 65° is 295): choosing one moves the zoom there, and the camera starts every stream with that framing. When the camera starts, the device writes zoom, pan and tilt again only where they are away from their defaults (some cameras frame the picture their own way at each start): a zoom set with the keys stays, and with the zoom back at 100 the next stream starts at the field of view kept in the camera. A menu control that does not list the value the camera reports, such as the C200's exposure mode, is not shown: once changed, it could not be set back. `GET /api/camera/details` lists the maker's settings with the standard controls, with ids from `0xc0000000` up, and `PUT /api/camera/control` sets them as it sets the others.

## Watermark

**Settings → Video → Watermark** (administrators) puts up to eight blocks of text and pictures into every stream: H.264, H.265, MJPEG, screenshots, recordings and RustDesk. The VPSS draws them into each output (the [region engine](ACCELERATORS.md#dwa-and-rgn)), so a viewer cannot remove them and they are the same for every viewer.

- **Blocks.** The editor composes each block from text (up to three lines, font size, colour, bold), an optional logo and a background, with an opacity, and sends it as a PNG with 8-bit alpha. A block is drawn for a 1920-pixel-wide picture, at most 960 × 270 and 256 KiB of PNG; all blocks together have at most as many pixels as one such block and 360 KiB of PNG. Each is scaled to the stream's width, so it covers the same share of every stream.
- **Placement.** Blocks are dragged in the preview, or put in a corner, at an edge or in the centre. A place is kept as a fraction of the free room inside the margin, so a layout lands the same way on 16:9, 16:10, 21:9 and portrait pictures. Blocks must not overlap: the VPSS draws at most two overlapping regions (two layers of eight).
- **Cost.** Video no longer goes [straight from capture](#video-straight-from-capture) while the watermark is on: every stream goes through the VPSS, about 6 ms more latency at 1080p60 and 25 ms at 2160p30. The video path status gives the watermark as the reason. The blocks take video memory on every output: up to about 4 MiB per output at 2160p.
- **Machine readers.** Screen text (OCR), crash-screen detection and MCP screenshots read the same outputs, so they see the watermark too.
- **USB camera.** A camera plugged into the device has a watermark of its own, set on the camera page (**Camera settings → Watermark**, administrators): the same editor, other blocks, on and off by itself. It is in everything that shows the camera: the camera page, RTSP `/camera` and the MCP camera picture (`camera_snapshot`). While it is on, the camera's MJPEG pictures go through the hardware (decoded, watermarked, encoded to H.264), so the camera must send MJPEG at up to 1920 × 1080; the HDMI video is not affected and may still go straight from capture. A device updated from a version with one watermark for both starts with the camera's as a copy of the video's.

Files: `/etc/nkos/watermark.json` and, for the camera, `/etc/nkos/camera_watermark.json` (on/off, margin, block places and pictures, the editor's design), each replaced whole on every change and part of the settings that backup, restore and reset handle. API: `GET` and `POST /api/vm/video/watermark`, and the same on `/api/camera/watermark` for the camera's (administrators). `POST` takes `enabled`, `margin`, `design` and `blocks`, each `{x, y, image}` with `x` and `y` in thousandths of the free room (0 left or top, 1000 right or bottom) and `image` a base64 PNG; a block without `image` keeps the saved picture of the same index.

## RTSP stream

**Settings → Services → RTSP** (administrators) offers the video to programs that open a stream by its address: OBS (Media Source), VLC, ffmpeg, recorders. It is off by default.

- **Address.** `rtsp://stream:<password>@<device>:8554/stream`. The page shows it with a copy button. The password is generated when the stream is first turned on; **New password** replaces it and disconnects the programs that use the old one. Authentication is RTSP Digest, so the password does not cross the network in clear; the video itself is not encrypted.
- **Picture.** The H.264 or H.265 stream of the remote console, at its codec, resolution, frame rate and bit rate: the device encodes once for every viewer. A codec change disconnects the RTSP clients; they reconnect at the new codec.
- **Sound.** With USB audio on, the session has a second track: the computer's sound as Opus (48 kHz stereo, 20 ms packets), from the same capture as the browser's audio. Video and sound carry times of one clock, so players keep them in step. The computer must play to the NanoKVM audio device.
- **Transport.** RTP over the RTSP TCP connection only, in packets of up to 16 KiB. Clients must request `unicast` explicitly. If they omit it, live555 assumes multicast and returns `461 Unsupported Transport`. A program that asks for UDP gets `461 Unsupported Transport` and retries over TCP (ffmpeg and OBS do this at once). The device sends key frames only when asked, so a lost UDP packet would spoil the picture until the next one.
- **Several programs** watch at once; each starts at a key frame. When all of them fall behind, the bit rate comes down (see the adaptive bit rate above); when the device itself falls behind, they lose whole frames and resume at the next key frame, which it then sends at once. A program that alone cannot keep up does not lower the picture of the others: what it has not taken waits for it, up to 2 MiB, and then it is disconnected.
- **USB camera.** `rtsp://stream:<password>@<device>:8554/camera` carries the H.264 of a USB camera plugged into the device, with the same user and password: turning RTSP on makes the camera watchable too. It is the stream the camera page plays: with the camera's [watermark](#watermark) on, the watermarked H.264 the device encodes, which starts at a key frame asked for the client; with the watermark off, the camera's own H.264, which starts at the camera's next key frame (about 2 s apart on a C200). With the watermark off the camera's stream must be H.264, as the camera page shows it (H.264 is what a camera that has it sends until MJPEG is chosen); with no camera, or MJPEG without the watermark, the address answers `404`. A change of the camera's stream (the watermark turned on or off, another size or codec, the camera unplugged) ends its RTSP clients' sessions and closes their connections; they reconnect to the new stream. A connection that also plays `/stream` stays open and keeps playing it. The camera keeps running while an RTSP client plays, and stops after the last one leaves when nothing else watches it. No sound on this address, and the camera's clients take no part in the adaptive bit rate.
- **Failed logins** count like web logins: after `security.loginMaxFailures` failures within `security.loginLockoutDuration`, the address is refused, even with the right password, until the lockout ends.
- **Connections.** At most 32, 8 of them from one address and not signed in. A connection that has not signed in after 120 s is closed.

The server is [live555](http://www.live555.com/liveMedia/), built into NanoKVM-Server and running on a thread of its own. File: `/etc/nkos/rtsp.json` (on/off, port, password, mode 0600), part of the settings that backup, restore and reset handle. API: `GET` and `POST /api/stream/rtsp` (administrators); `POST` takes `enabled`, `port` (1–65535, not 80 or 443) and `newPassword: true`.

## Incident recorder

**Settings → Video → Recorder** (administrators) keeps the last minutes of the computer's screen in the device's memory, to see afterwards what happened: a crash, a restart, what somebody did. It is off by default. While it is on, everything on the screen is recorded, passwords included.

- **What is recorded.** The H.264 or H.265 stream of the remote console, at its codec, resolution, frame rate and bit rate, without sound. The encoder runs all the time then, also with nobody watching; viewers share it. The recorder does not hold the codec: a viewer that needs the other one gets it, and the recording goes on in that codec. A viewer whose connection makes the Auto bit rate step down lowers it for the recording too.
- **Memory.** 64 MiB, and 128 MiB on a device with 512 MiB of memory or more (NanoKVM Pro). It is taken as the recording grows. The limit is a size, not a time. Measured at 1080p60 with the Auto bit rate, two minutes take 2 to 4 MiB of a still desktop, 25 to 32 MiB of scrolling, moving windows and typing, and 281 MiB of full-screen motion: 64 MiB hold more than half an hour, four to five minutes, and 17 to 26 seconds of these. The oldest pictures go in whole key frame intervals of up to 10 seconds, which is why the last figure varies.
- **Short of memory.** The recorder stops growing when less than 48 MiB (128 MiB on the larger devices) would be left, and gives up its oldest part, 8 MiB at a time, when less than that is left (16 MiB while the text on the screen is read and a crash is saved, so that the minutes before it are not given up) or when the encoder gets no pictures although there is a signal. An `.xz` image that needs a window of about 64 MiB to be [unpacked](STORAGE-TRANSFER-SAFETY.md#compressed-images) gets what it lacks at once, if the recorder can give all of it. A kept recording gives up nothing for an image, and gives way only below 16 MiB. It keeps at least 8 MiB and grows back after a minute with enough memory.
- **Parts.** The recording is a list of parts, each of which downloads as one MP4 file, whole or its last minutes. A new part begins when the resolution, the codec or another parameter of the stream changes, and after a pause of more than 5 seconds, such as a lost signal. Files begin at a key frame, so they can start up to 10 seconds early.
- **Keep the recording** stops recording, so that nothing is replaced until it is resumed. A download does not stop the recording; what it has yet to send is not replaced.
- **On the card only crashes.** The recording is lost when the server or the device restarts, when the recorder is turned off and when the power goes. Nothing is written to the card, except with **Save crashes to the card** on (below).
- **Without a signal** for 10 seconds the encoder is let go until the signal is back. The HDMI idle timeout does not stop the capture while the recorder is on.
- **Crash watch.** To read the text of a crashed screen, the crash watch needs the memory of the encoder: with nobody watching, the recorder pauses for those seconds and then goes on in a new part.

**Save crashes to the card** (off by default) saves the recording when the crash watch recognises a blue screen or a kernel panic. It turns the watch on by itself, also when no notification channel takes its events; text recognition has to be installed and on, and the input at most Full HD.

- **What is saved.** Up to 3 minutes before the screen changed to the crash, as far as the memory reaches back, and the crash until it was recognised, 10 to 30 seconds. A crash that comes in another resolution or codec makes a second MP4 file.
- **When.** The watch looks every 10 seconds and reads the text of a screen that holds still. A picture that stands still takes little memory, so what came before is still there. A stop screen the classifier is sure of is saved without its text, also while somebody watches. A panic has to be read, and that waits while a browser shows the video: if a page stays open for longer than the memory reaches back, the recording is gone by then.
- **Where.** `/data/.nanokvm/recordings`, which the file page does not show. The 5 newest crashes are kept, and 256 MiB of the card stay free: older crashes go first, and without enough room nothing is saved and the page says why. Backups do not contain them, and resetting the settings does not remove them.
- The event log's entry of the crash opens the page with the recording.

File: `/etc/nkos/recorder.json` (both switches), part of the settings that backup, restore and reset handle. API (administrators): `GET /api/stream/recorder` for the state, the parts and the saved crashes, `POST` takes `enabled`, `save_crashes`, `held` and `clear: true`; `GET /api/stream/recorder/download?clip=<id>` sends a part, with `&last=<seconds>` its end only; `GET /api/stream/recorder/saved/download?id=<id>&part=<n>` sends a file of a saved crash and `POST /api/stream/recorder/saved/delete` with `id` removes one. The server puts the MP4 together from memory (`server-cpp/src/video/recorder.cpp`, `clip_store.cpp`, `mp4.cpp`, `saved_recordings.cpp`).

## Video straight from capture

The CSI bridge writes NV21 (4:2:0) directly into the capture buffers for both H.264 and H.265. At the input resolution, the video encoder can read those buffers directly. The server can request a lower frame rate by taking fewer frames. Scaling, mirror, flip and a [watermark](#watermark) use the VPSS.

On SG2002 with only MJPEG viewers and 4:2:2 selected, the bridge writes packed UYVY and the JPEG output preserves its chroma resolution. A video viewer joining switches capture to NV21. After the last video reader leaves, continuing JPEG readers recover 4:2:2 following a two-second grace period. Frame detection uses 4:2:0. Changing the bridge format restarts capture once. Switching between video codecs in NV21 keeps that capture format.

MJPEG uses the VPSS for full-range JPEG colour in both sampling modes. This applies to full pictures and tiles. With video active, MJPEG is paced at up to 30 fps. When both outputs request a width above 1920 pixels, the wide output goes to video and MJPEG scales to a width of 1920.

**The switch.** **Video settings → Video straight from capture** controls direct video reads for both codecs (stored in `/etc/nkos/hevc_vi_direct`). Disabling it sends video through VPSS. Direct NV21 requires the VI driver's `nk_yuv420` parameter. H.265 also supports direct packed capture when the codec driver's `nk_packed_src` parameter is enabled.

## Capture buffers

With the 144 MiB shared CMA region, inputs up to 2560×1440 use four VI source buffers and a ready queue of one frame: a reader delayed by CPU work takes the latest completed frame, and an unread frame is replaced rather than queued, so no backlog builds up. Larger inputs, and smaller or fixed video memory, use fewer buffers and no ready queue. Startup logs the buffer count, queue depth and reason.

A VPSS output that is turned off (video straight from capture, or no readers) releases its private buffer pool once the encoder has returned its last frame, and gets it back before it is enabled again.

The encoders code whole blocks: H.264 in steps of 16 rows and columns, H.265 in steps of 8. 1080 rows are followed by 8 more in H.264, 1050 by 6 in both codecs. The stream tells the decoder to cut them off, but Chrome with hardware decoding blends their colour into the last visible row and column. `libkvm_mmf` therefore repeats the colour of the picture's last row and column in them, and the capture buffers have room for them. For that it opens the H.264 encoder with the full 1088 rows (given 1080, the stream has green in the others, whatever is in memory) and writes the picture's size into the stream's SPS.

Once the detector reports no HDMI signal, video reads are refused. Before that, a reader can still receive the last frame completed before the source stopped.

## Colour

The HDMI receivers send limited-range BT.709 YCbCr, which both video codecs declare in their VUI. The VPSS input uses the receiver matrix (osdrv patch 0010). Its dedicated JPEG output converts to full-range BT.601 for both NV16 and NV21. Feeding the native capture straight to the JPEG encoder on Cube decoded black at 16 and white at 235. The JPEG output through VPSS decoded the same patches at 0 and 255, including while video was active. RustDesk converts every stream as limited-range BT.601 and ignores the VUI. The kernel module and the native library must match: on a kernel without patch 0010, `/proc/cvitek/vpss` does not show `BT709` and the library keeps the vendor matrices.

On a NanoKVM Pro the capture is limited-range BT.709 too. H.264 and H.265 take it as it is and declare it, and the CPU converts it to full-range BT.601 for JPEG (`soc/ax630c/rootfs/colour.h`).

JPEG quality 50 is encoded as 51, because the encoder rejects a quality factor of exactly 50.

The source decides the RGB range on HDMI. In CE video formats such as 1920×1080 at 60 Hz it sends limited-range RGB (16–235) unless the monitor says it accepts either, and the receivers convert RGB as if it were full range, so black would arrive as 16. Every monitor profile except the stock one carries a CTA Video Capability Data Block with QS=1 (`parts/edid/edid-rgb-range.py`, the last step of the profile build), so the source may send full-range RGB; NVIDIA cards do so by default. QY stays 0, because capture expects limited-range YCbCr from the receiver. A source that ignores the block, or is set to limited range by hand, still sends limited range: set its output to full range (NVIDIA: *Output dynamic range*). The stock EDID of an LT6911D declares no RGB range, which is why its first start programs the saved profile.

A device that programmed a profile without the block gets the current version of the same profile (same resolution and rate) once, on its first start. A Cube or Lite with an LT6911C or LT6911UXC reads its receiver once instead, and if the EDID lacks the block, programs the saved profile (an LT6911C its Cube profile). An LT6911UXC applies it at once; an LT6911C shows the power-cycle reminder, and the colours are right after the next power cycle. `/var/lib/nanokvm/device/monitor_rgb_range_checked` records that the check ran.
