# Documentation site

The pages of [`docs/`](../docs/README.md) as a website, built with
[VitePress](https://vitepress.dev): `https://dormancygrace.github.io/NanoKVM-OS/docs/`.
The Markdown files stay as they are on GitHub; this folder holds only the
configuration.

- **Menu**: the index of `docs/README.md`. Each `##` heading is a group, and
  each linked page in its list is an entry, so a new page goes on the site
  once it is in the index. `docs/README.md` is the start page.
- **Links**: links between pages stay on the site. Links to files outside
  `docs/`, or to files in it that are not pages (MCP configurations, licence
  texts), open the file on GitHub. A link to a missing page or file fails
  the build. Heading anchors are made as GitHub makes them, so a
  `PAGE.md#section` link works in both places.
- **Edit this page**: every page ends with a link that opens its file in the
  GitHub editor. Without write access, GitHub makes a fork and offers a pull
  request with the change.

## Building

With Node 26 and pnpm (the versions of `.nvmrc` and the web interface):

```sh
cd docs-site
pnpm install --frozen-lockfile
pnpm build      # .vitepress/dist
pnpm preview    # http://localhost:4173/NanoKVM-OS/docs/
pnpm dev        # live preview while editing docs/
```

CI builds the site for every change to `docs/` or `docs-site/`
(**Documentation site** in `ci.yml`).

## Publication

The project has one GitHub Pages site, and the APK repositories that devices
update from are on it. In the **APK repository** workflow:

- **Build the documentation site** runs pnpm and VitePress on a runner of its
  own, with read-only repository access, and passes on only the static files.
- **Check the Pages tree** puts them into a fresh `docs/` of the package
  candidate and checks the result with `pages_store.py --check-pages`: the
  package store, every repository index, `docs/index.html`, nothing but files
  and folders under `docs/`, and the Pages size limit on the whole tree.
- **Sign repository index** signs the indexes first and only then adds the
  documentation, without running anything from it. It checks the final tree
  again (`--signed`) before handing it to Pages.

After a change to `docs/`, `docs-site/`, the logo, or the Node version lands on
`main`, **Publish documentation** rebuilds just the documentation. It can also
be run manually from `main`. The package and documentation workflows share
one deployment queue. Each builds the documentation from the current main
branch once it has the queue, so a delayed run can pick up newer edits.

GitHub Pages replaces the whole site on deployment. Each deployment therefore
records the SHA-256 of every published file outside `docs/` in a manifest under
`docs/`. Its URL identifies the Actions run and attempt. The documentation
workflow looks up the last successful Pages deployment, restores those files
byte for byte, and replaces `docs/`. It does not ingest pending packages or use
the release signing key. A missing package or a digest mismatch stops deployment.

The workflow restores the deployed `github-pages` artifact from Actions (kept
for seven days) and verifies package files against the published manifest.
If the documentation matches too, it skips deployment. Re-running just the
deployment job reuses the assembled artifact only while the same Pages deployment
is live. If another publication has succeeded, start a new **Publish documentation**
run to assemble against the current site.
After artifact expiry, the workflow can still restore files from Pages and
verify their hashes. For an older site without a manifest or retained artifact,
run **APK repository** once on `main` to seed the manifest.
