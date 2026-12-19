# Browser video presentation

Choose **Renderer** and **Scaling** in Settings → Interface → Graphics. Both
take effect immediately in this browser. They are independent of the Direct
playback delay. The active renderer and any reason for switching appear under
the controls. Classic MJPEG always uses an image.

## Sources and consumers

```text
Direct WebSocket -> encoded recording tap -> VideoDecoder -> playout -> VideoFrame
                                                                     |    |
                                                           screenshot    worker surface
                                                                          |
WebRTC peer -> received tracks -> video -------+-> optional canvas         |
                       |                       |          |               |
                stream recording               |          v               v
                                               |       viewport, crop and DOM input
MJPEG tiles -> ordered ImageBitmaps -> canvas -+-> optional canvas
                                               |
                                   snapshot, magnifier, analysis
Classic MJPEG -------------------------> image
```

On the original path the browser scales a full-size canvas or native element.
With acceleration off, Standard keeps this path. For Direct, a session that
started with processing can also hand off an ImageBitmap after a switch back
to Canvas. The transferred DOM canvas never changes context type. The worker
ships inline with the Direct player to survive a device restart. Other players
load the optional renderer chunk only for processing. Each player owns its
surfaces, timers, textures and pipeline state.

| Source                 | Source path  | Automatic or explicit GPU                       | Capture and recovery                                   |
| ---------------------- | ------------ | ----------------------------------------------- | ------------------------------------------------------ |
| Direct H.264 and H.265 | Full-size 2D | Worker external texture or WebGL2 video upload  | Encoded packets, last source frame or idle snapshot    |
| WebRTC H.264 and H.265 | Native video | Per-frame video import and separate overlay     | Original video or received tracks                      |
| Tiled MJPEG            | Full-size 2D | Persistent texture with dirty rectangle uploads | Full-size reconstruction canvas and its capture stream |
| Classic MJPEG          | Native image | Browser scaling                                 | Original image                                         |

A submit borrows its source synchronously. Direct closes the decoded frame and
any HEVC visible-rectangle wrapper in the existing finally block. Only processed
output keeps a clone of the last source. Replacement closes it. After 350 ms
without a new decoded frame an independent 2D snapshot releases the decoder
surface. Repeated resize events cannot renew this lease. Concurrent PNG
requests share an encode and never resize the live output. The magnifier maps
original coordinates into the Direct backing dimensions, so its detail is
limited by that surface. Pointer geometry stays in original media coordinates.

The tile stream closes decoded bitmaps after the entire message has been
applied. Full-size 2D reconstruction costs one draw per changed tile but keeps
captureStream, region analysis and recovery independent of GPU state. One
texture upload per dirty tile and one presentation per message follow. A full
upload seeds a new surface after initialization, visibility changes or resize.
A failed decode, invalid update or discontinuous partial size reconnects to
obtain a whole picture. No transport protocol changes are needed.

## Rendering and fallback

Standard GPU scaling uses linear sampling. High quality uses two separable
Mitchell-Netravali passes (B = C = 1/3) with a reusable RGBA8 intermediate.
At source size both GPU paths use a single pass. The browser converts video
colors to RGB. The filter operates on those encoded values. The sampling
radius is capped at 32 source pixels per axis. CSS transforms and device pixel
ratio determine the target, capped at source size. Overlays share the same
viewport transform and never intercept input.

Auto tries WebGPU, hardware WebGL2, then Canvas 2D at both quality levels. Video
can always return to native playback. An explicit preference starts at its
chosen backend. Native applies to WebRTC and classic MJPEG. On plain HTTP,
WebGPU may be unavailable and Direct still requires WebCodecs. A failed
renderer does not overwrite preferences. Revisiting a preference starts a
fresh attempt.

Each attempt owns a fresh surface. WebGPU validates the adapter, device,
pipeline and texture limits in the execution environment, times out startup
after four seconds and handles validation errors and device loss. Queue progress
is sampled every eight submissions without waiting in the render loop.
WebGL2 rejects major performance caveats and known software renderers, checks
framebuffer completeness and downgrades immediately on context loss. Old
callbacks cannot install a renderer after disposal. The player repaints a
static source on fallback. The canvas output can request a keyframe on 2D
restoration when no separate retained picture is available.

The external texture is local to command submission. Its physical copy cost
depends on the browser and decoder. Worker bitmap transfer or drawing onto an
already acquired 2D output may incur extra work. There is no per-frame pixel
readback. Analysis still samples a small canvas on demand. A future reduction
can consume the same borrowed source or tile texture and return small numeric
results without changing the transport. USB webcam encoding and xterm's WebGL
addon have independent lifecycles.

## Checking a change

Open the console with `?directStats=1#/screen`. The existing `painted` counter
and `receiveToPaintMs` measure successful submission from the worker. They
cannot measure scanout or end-to-end KVM latency. Compare `received`, `decoded`,
`painted`, `overwrittenBeforeRefresh`, `playoutDrops`, `renderer` and
`rendererFallback` under the same codec, playback mode, display size and load.
Use a static desktop with Frame Detect for switching and a scrolling terminal
for throughput. Resize during a PNG capture and verify dimensions against the
source. Record before switching and inspect the resulting file. With tiled
MJPEG compare both a cursor update and a full picture. Verify that the bottom
right of the input-region magnifier remains in bounds at fractional scale.

For WebRTC use `?webrtcStats=1#/screen`. Chrome can mark frames on an
occluded native video as dropped even when its frames are being sampled by
a visible canvas. Processed output therefore reports `submittedFps` and
leaves native playback counters unset. A renderer switch starts a fresh
measurement interval. RTP drops and decoded frames still come from the peer.

## Terminal graphics

Settings → Interface → Graphics controls both shell and serial terminals.
Auto opens Ghostty unless the user saved a DOM preference. Selecting xterm.js
skips the Ghostty download. If Ghostty or WebAssembly fails to load within
eight seconds, xterm.js opens before the session connects. Changing engines
applies to the next terminal. Each toolbar reports the active engine and renderer.

Auto rendering tries WebGPU, WebGL2, then the engine's software path. Ghostty
paints glyphs and selection on Canvas 2D. The GPU presents the painted canvas
on render events, uploading only repainted rows between resizes.
Disabling acceleration or losing both GPU backends reveals
the original canvas. With xterm.js the fallback is DOM. Changing renderers
retains the session and scrollback. Disabling acceleration keeps saved choices.

The WebGPU addon uses the xterm.js 6 renderer service and theme palette.
Recheck the private bridge when upgrading xterm.js. The GPU draws a grid of
glyphs for plain ASCII, Latin-1 and Cyrillic with indexed or RGB colors. The
DOM renderer handles cursor rows, selection, complex characters and styled
rows. Startup is bounded to four seconds and device loss falls back to
the WebGL addon. Explicit WebGL2 starts there, and DOM skips GPU setup.
