# NanoKVM OS live demo

Run these commands in `web/` after `pnpm install --frozen-lockfile`.

```sh
pnpm demo:build
pnpm demo:preview
```

Only `dist-demo/` is meant for static hosting. Copy its contents to a directory
such as `/NanoKVM-OS/demo/` and serve the trailing slash URL. Relative assets
and hash navigation work without a server rewrite. No deployment runs here.

The English demo uses the overview's host, sensor and switch cards with
in-memory hooks. Choose one of four computers, switch the theme, and change
which readings appear on Overview. The HDMI picture is synthetic. Reloading
resets the session. The console does not send keyboard or mouse input.
The static build needs no API, service worker or device. Its content security
policy blocks fetch and WebSocket connections.

## Record the README tour locally

The optional recorder runs on a separate copy. It embeds local fonts in
the frames and encodes the GIF in the browser. Keep this copy off Pages.

```sh
work=$(mktemp -d)
npm install --prefix "$work" --ignore-scripts html-to-image@1.11.13 gifenc@1.0.3
node demo/tour.mjs "$work/node_modules" "$work/tour"
python3 -m http.server 4632 --directory "$work/tour" --bind 127.0.0.1
```

Open `http://localhost:4632/` at 100% zoom. When the tour ends, click
**Download GIF** above the demo. Review the loop before replacing the README
image. Stop the local server with Ctrl+C.
