// Prepare a local recording copy. Nothing in this directory goes to Pages.
import { copyFileSync, cpSync, mkdirSync, readdirSync, readFileSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';

const [, , modules, output] = process.argv;
if (!output) throw new Error('Usage: node demo/tour.mjs <node_modules> <new directory>');
mkdirSync(output);
cpSync('dist-demo', join(output, 'device'), { recursive: true });
copyFileSync(join(modules, 'html-to-image/dist/html-to-image.js'), join(output, 'device/image.js'));
copyFileSync(join(modules, 'gifenc/dist/gifenc.esm.js'), join(output, 'device/gif.js'));
copyFileSync('demo/record.mjs', join(output, 'device/record.mjs'));
// html-to-image resolves font URLs against the document when it clones the styles.
for (const font of readdirSync('dist-demo/assets').filter((name) => name.endsWith('.woff2')))
  copyFileSync(join('dist-demo/assets', font), join(output, 'device', font));
const index = join(output, 'device/index.html');
// Only the recorder fetches the local font files to embed them in each frame.
writeFileSync(
  index,
  readFileSync(index, 'utf8')
    .replace('<html ', '<html data-record ')
    .replace("connect-src 'none'", "connect-src 'self' blob: data:")
    .replace(
      '</body>',
      '<script src="./image.js"></script><script type="module" src="./record.mjs"></script></body>'
    )
);
writeFileSync(
  join(output, 'index.html'),
  '<title>NanoKVM OS tour</title><iframe width="1440" height="900" src="./device/"></iframe>'
);
