import { applyPalette, GIFEncoder, quantize } from './gif.js';

const frames = [
  [null, 2100],
  ['header button', 1500],
  ['nav a[href="#/screen"]', 1700],
  ['button[aria-label^="2 ·"]', 1800],
  ['header button', 1400],
  ['nav a[href="#/sensors"]', 1600],
  ['label:last-child input', 1300],
  ['nav a[href="#/"]', 2200]
];

async function record() {
  const root = document.querySelector('#root');
  const gif = GIFEncoder();
  await document.fonts.ready;
  const fontEmbedCSS = await window.htmlToImage.getFontEmbedCSS(root);
  for (const [selector, delay] of frames) {
    if (selector) document.querySelector(selector).click();
    // Allow the theme transition and the sensor grid's ResizeObserver to settle.
    await new Promise((done) => setTimeout(done, 450));
    const width = 1200,
      height = 880;
    if (root.scrollHeight > height || root.scrollWidth > width)
      throw new Error('Tour exceeds the frame');
    const canvas = await window.htmlToImage.toCanvas(root, {
      width,
      height,
      fontEmbedCSS,
      pixelRatio: 1,
      backgroundColor: getComputedStyle(document.body).backgroundColor
    });
    const { data } = canvas.getContext('2d').getImageData(0, 0, width, height);
    const palette = quantize(data, 256);
    gif.writeFrame(applyPalette(data, palette), width, height, { palette, delay });
  }
  gif.finish();
  const link = document.createElement('a');
  link.href = URL.createObjectURL(new Blob([gif.bytes()], { type: 'image/gif' }));
  link.download = 'NanoKVM-OS-tour-preview.gif';
  link.textContent = 'Download GIF';
  document.body.prepend(link);
}
window.addEventListener('load', () =>
  record().catch((error) => {
    document.body.innerText = error.message;
  })
);
