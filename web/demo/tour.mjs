// Prepare a local recording copy. Nothing in this directory goes to Pages.
import { copyFileSync, cpSync, mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';

const [, , modules, output] = process.argv;
if (!output) throw new Error('Usage: node demo/tour.mjs <node_modules> <new directory>');
mkdirSync(output);
cpSync('dist-demo', join(output, 'device'), { recursive: true });
copyFileSync(join(modules, 'html-to-image/dist/html-to-image.js'), join(output, 'device/image.js'));
copyFileSync(join(modules, 'gifenc/dist/gifenc.esm.js'), join(output, 'device/gif.js'));
copyFileSync('demo/record.mjs', join(output, 'device/record.mjs'));
const index = join(output, 'device/index.html');
// Only the recorder fetches the local font files to embed them in each frame.
writeFileSync(
  index,
  readFileSync(index, 'utf8')
    .replace("connect-src 'none'", "connect-src 'self'")
    .replace(
      '</body>',
      '<script src="./image.js"></script><script type="module" src="./record.mjs"></script></body>'
    )
);
writeFileSync(
  join(output, 'index.html'),
  '<title>NanoKVM OS tour</title><iframe width="1200" height="900" src="./device/"></iframe>'
);
