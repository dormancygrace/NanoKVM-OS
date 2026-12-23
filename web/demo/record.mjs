import { applyPalette, GIFEncoder, quantize } from './gif.js';

const frames = [
  [null, 1600],
  ['form button[type="submit"]', 2200],
  ['button[aria-label="Light theme"]', 1700],
  ['button[aria-label^="2 ·"]', 2200],
  ['aside a[href="#/overview"]', 1200],
  ['button[aria-label="Dark theme"]', 1400],
  ['a[href="#/settings/services-host-sensors"]', 1900],
  ['aside a[href="#/overview"]', 1000],
  ['a[href="#/media"]', 1800],
  ['aside a[href="#/overview"]', 1300]
];

async function control(selector) {
  for (let i = 0; i < 100; i++) {
    const target = document.querySelector(selector);
    if (target) return target;
    await new Promise((done) => setTimeout(done, 100));
  }
  throw new Error('Missing control ' + selector + ' at ' + location.hash);
}

async function record() {
  const root = document.querySelector('#root');
  const gif = GIFEncoder();
  root.style.height = '900px';
  root.style.transform = 'translateZ(0)';
  document.documentElement.style.overflow = 'hidden';
  await control('form input[type=password]');
  await document.fonts.ready;
  const style = document.createElement('style');
  style.textContent = '* {scrollbar-width:none!important}';
  document.head.append(style);
  const inputValue = Object.getOwnPropertyDescriptor(HTMLInputElement.prototype, 'value').set;
  for (const input of root.querySelectorAll('form input')) {
    inputValue.call(input, 'admin');
    input.dispatchEvent(new Event('input', { bubbles: true }));
  }
  const fontEmbedCSS = await window.htmlToImage.getFontEmbedCSS(root);
  for (const [selector, delay] of frames) {
    if (selector) {
      const target = await control(selector);
      target.click();
      if (selector.startsWith('form')) await control('button[aria-label^="2 ·"]');
    }
    // Allow the theme transition and the sensor grid's ResizeObserver to settle.
    await new Promise((done) => setTimeout(done, 850));
    const width = 1440,
      height = 900;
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
  link.download = 'NanoKVM-OS-live-login.gif';
  link.textContent = 'Download GIF';
  document.body.prepend(link);
}
window.addEventListener('load', () =>
  record().catch((error) => {
    document.body.innerText =
      error.message || String(error) + ' ' + error.target?.src?.slice(0, 60);
  })
);
