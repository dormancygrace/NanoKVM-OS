// The documentation site: the Markdown files of docs/ as they are on GitHub, published under the
// project's Pages address next to the APK repository (/NanoKVM-OS/docs/).
import { readFileSync, statSync } from 'node:fs';
import { createRequire } from 'node:module';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

import type MarkdownIt from 'markdown-it';
import { defineConfig, type DefaultTheme } from 'vitepress';

const repo = 'https://github.com/dormancygrace/NanoKVM-OS';
const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '../..');
const docs = path.join(root, 'docs');
const vitepress = createRequire(import.meta.url).resolve('vitepress/package.json');
const vue = path.dirname(createRequire(vitepress).resolve('vue/package.json'));

// The logo of the web interface (web/public/nanokvm-os-connection.svg), inline: docs/ has no
// public folder of its own.
const logo =
  'data:image/svg+xml,' +
  encodeURIComponent(readFileSync(path.join(root, 'web/public/nanokvm-os-connection.svg'), 'utf8'));

// The sidebar is the index of docs/README.md: each "## " heading is a group, and every link to a
// page in its list items is an entry. Adding a page to the index adds it to the site.
function sidebar(): DefaultTheme.SidebarItem[] {
  const groups: DefaultTheme.SidebarItem[] = [];
  for (const line of readFileSync(path.join(docs, 'README.md'), 'utf8').split('\n')) {
    const heading = /^## (.+)$/.exec(line);
    if (heading) groups.push({ text: heading[1], collapsed: false, items: [] });
    else if (groups.length && line.startsWith('- '))
      for (const [, text, file] of line.matchAll(/\[([^\]]+)\]\(([A-Z0-9-]+)\.md\)/g))
        groups.at(-1)!.items!.push({ text, link: '/' + file });
  }
  return groups;
}

// A relative link to a file outside docs/, or to a file that is not a page (MCP configurations,
// licence texts), opens it on GitHub; page links stay with the site.
function githubLinks(md: MarkdownIt) {
  md.core.ruler.push('github-links', (state) => {
    const page = path.dirname(state.env.relativePath ?? '');
    for (const block of state.tokens)
      for (const token of block.children ?? []) {
        if (token.type !== 'link_open') continue;
        const href = token.attrGet('href');
        if (!href || /^([a-z]+:|#|\/)/i.test(href)) continue;
        const [file, anchor] = href.split('#');
        const target = path.posix.normalize(path.posix.join('docs', page, file));
        if (target.startsWith('docs/') && file.endsWith('.md')) continue;
        const kind = statSync(path.join(root, target)).isDirectory() ? 'tree' : 'blob';
        token.attrSet('href', `${repo}/${kind}/main/${target}${anchor ? '#' + anchor : ''}`);
      }
  });
}

export default defineConfig({
  title: 'NanoKVM OS',
  description: 'An open firmware for the Sipeed NanoKVM: documentation',
  lang: 'en',
  base: process.env.DOCS_BASE ?? '/NanoKVM-OS/docs/',
  srcDir: '../docs',
  outDir: process.env.DOCS_OUT ?? '.vitepress/dist',
  // docs/README.md is the index on GitHub and the start page here.
  rewrites: { 'README.md': 'index.md' },
  cleanUrls: true,
  head: [['link', { rel: 'icon', type: 'image/svg+xml', href: logo }]],
  // The pages are outside this package, with no node_modules above docs/: they get the Vue that
  // VitePress itself uses.
  vite: {
    resolve: {
      alias: [{ find: /^vue($|\/)/, replacement: vue + '$1' }]
    }
  },
  markdown: {
    config: githubLinks,
    // Heading anchors as GitHub makes them, so the same #links work in both places: punctuation
    // is dropped (fip.bin -> fipbin), not turned into a dash.
    anchor: {
      slugify: (text: string) =>
        text
          .trim()
          .toLowerCase()
          .replace(/[^\p{L}\p{N}\s_-]/gu, '')
          .replace(/\s/g, '-')
    },
    languageAlias: { udev: 'ini' }
  },
  themeConfig: {
    logo,
    nav: [
      { text: 'Live Demo', link: 'https://dormancygrace.github.io/NanoKVM-OS/docs/demo/' },
      { text: 'Releases', link: `${repo}/releases` },
      { text: 'Discussions', link: `${repo}/discussions` }
    ],
    sidebar: sidebar(),
    socialLinks: [{ icon: 'github', link: repo }],
    search: { provider: 'local' },
    editLink: {
      pattern: `${repo}/edit/main/docs/:path`,
      text: 'Edit this page on GitHub'
    },
    outline: { level: [2, 3] }
  }
});
