# NanoKVM OS live demo

Run these commands in `web/` after `pnpm install --frozen-lockfile`.

```sh
pnpm demo:build
pnpm demo:preview
```

Sign in with **admin / admin**. The demo uses the application's login form,
router, console, settings and translations. Switch between four simulated
hosts, change the theme, try USB presets or mount a sample image. Type
`help` in the simulated terminal. Reload, sign out or use **Reset** to
discard the tab's changes.

The demo build substitutes an in-memory API, preferences, synthetic HDMI
display and terminal. No real input is forwarded. Hardware operations,
network services, software installation and uploads are simulated or
unavailable. Use sample data only. The static site's content security policy
blocks fetch and WebSocket connections. Firmware builds use the normal entry
point and do not import these adapters.

The shared documentation build places `dist-demo/` under `docs/demo/` on
Pages. Serve the trailing slash URL. Relative assets and hash navigation work
without a server rewrite.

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
