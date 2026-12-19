import assert from 'node:assert/strict';
import { execFileSync, spawn } from 'node:child_process';
import { mkdtempSync, rmSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { dirname, join, resolve } from 'node:path';
import test from 'node:test';
import { fileURLToPath } from 'node:url';
import { createServer } from 'vite';

const webRoot = resolve(dirname(fileURLToPath(import.meta.url)), '..');

function findBrowser() {
  for (const name of ['google-chrome', 'google-chrome-stable', 'chromium', 'chromium-browser']) {
    try {
      const path = execFileSync('which', [name], {
        encoding: 'utf8',
        stdio: ['ignore', 'pipe', 'ignore']
      }).trim();
      if (path) return path;
    } catch {
      // Try next binary.
    }
  }
  return null;
}

async function runInChrome(browserPath, pageUrl, expression) {
  const userDataDir = mkdtempSync(join(tmpdir(), 'nanokvm-smooth-'));
  const chrome = spawn(
    browserPath,
    [
      '--headless=new',
      '--no-sandbox',
      '--disable-gpu-sandbox',
      '--remote-debugging-port=0',
      `--user-data-dir=${userDataDir}`,
      '--enable-unsafe-swiftshader',
      '--use-gl=angle',
      'about:blank'
    ],
    { stdio: ['ignore', 'pipe', 'pipe'] }
  );

  let ws;
  try {
    const wsUrl = await new Promise((resolveUrl, rejectUrl) => {
      const timer = setTimeout(
        () => rejectUrl(new Error('Chrome DevTools startup timeout')),
        15000
      );
      let stderr = '';
      chrome.stderr.on('data', (chunk) => {
        stderr += chunk.toString();
        const match = stderr.match(/DevTools listening on (ws:\/\/[^\s]+)/);
        if (match) {
          clearTimeout(timer);
          resolveUrl(match[1]);
        }
      });
      chrome.once('exit', (code) => {
        clearTimeout(timer);
        rejectUrl(new Error(`Chrome exited early (${code}): ${stderr.slice(-400)}`));
      });
    });

    const baseHttp = wsUrl.replace(/^ws:\/\//, 'http://').replace(/\/devtools\/browser\/.*$/, '');
    const targets = await fetch(`${baseHttp}/json/list`).then((r) => r.json());
    const pageTarget = targets.find((item) => item.type === 'page') ?? targets[0];
    assert.ok(pageTarget?.webSocketDebuggerUrl, 'No Chrome page target available');

    ws = new WebSocket(pageTarget.webSocketDebuggerUrl);
    await new Promise((ok, fail) => {
      ws.addEventListener('open', ok, { once: true });
      ws.addEventListener('error', fail, { once: true });
    });

    let nextId = 1;
    const pending = new Map();
    const events = [];
    ws.addEventListener('message', (event) => {
      const msg = JSON.parse(String(event.data));
      if (msg.id && pending.has(msg.id)) {
        const { resolve: ok, reject: fail } = pending.get(msg.id);
        pending.delete(msg.id);
        if (msg.error) fail(new Error(msg.error.message));
        else ok(msg.result);
      } else if (msg.method) {
        events.push(msg);
      }
    });
    const send = (method, params = {}) =>
      new Promise((ok, fail) => {
        const id = nextId++;
        pending.set(id, { resolve: ok, reject: fail });
        ws.send(JSON.stringify({ id, method, params }));
      });

    await send('Page.enable');
    await send('Runtime.enable');
    await send('Page.navigate', { url: pageUrl });
    await new Promise((ok, fail) => {
      const deadline = Date.now() + 15000;
      const poll = () => {
        if (events.some((e) => e.method === 'Page.loadEventFired')) return ok();
        if (Date.now() > deadline) return fail(new Error('Page load timeout'));
        setTimeout(poll, 25);
      };
      poll();
    });

    const evaluated = await send('Runtime.evaluate', {
      expression,
      awaitPromise: true,
      returnByValue: true
    });
    if (evaluated.exceptionDetails) {
      throw new Error(
        evaluated.exceptionDetails.exception?.description ||
          evaluated.exceptionDetails.text ||
          'Browser test exception'
      );
    }
    return evaluated.result?.value;
  } finally {
    try {
      ws?.close();
    } catch {
      // Ignore close errors.
    }
    chrome.kill('SIGKILL');
    await new Promise((ok) => chrome.once('exit', ok));
    rmSync(userDataDir, { recursive: true, force: true });
  }
}

test('browser integration: orientation, downscale quality, fallback, context loss, magnifier, recording', async (t) => {
  const browser = findBrowser();
  if (!browser) {
    t.skip('No Chromium/Chrome binary available');
    return;
  }

  const server = await createServer({
    root: webRoot,
    server: { host: '127.0.0.1', port: 0, strictPort: false },
    logLevel: 'silent'
  });
  await server.listen();
  const address = server.httpServer.address();
  const baseUrl = `http://127.0.0.1:${address.port}`;

  try {
    const report = await runInChrome(
      browser,
      `${baseUrl}/`,
      `(async () => {
        const { FrameDownscaler } = await import('/src/pages/desktop/screen/downscaler.ts');
        const {
          getMediaSourceSize,
          getScreenMediaElement,
          mapMediaRectToBacking,
          publishScreenMediaElement
        } = await import('/src/pages/desktop/screen/geometry.ts');
        const { captureRecordingSource } = await import('/src/lib/recording.ts');

        const readPixel = (canvas, x, y) => {
          const probe = document.createElement('canvas');
          probe.width = canvas.width;
          probe.height = canvas.height;
          const ctx = probe.getContext('2d');
          ctx.drawImage(canvas, 0, 0);
          return Array.from(ctx.getImageData(x, y, 1, 1).data);
        };

        const makeQuadrants = (w, h) => {
          const src = document.createElement('canvas');
          src.width = w;
          src.height = h;
          const ctx = src.getContext('2d');
          ctx.fillStyle = '#ff0000'; ctx.fillRect(0, 0, w / 2, h / 2);
          ctx.fillStyle = '#00ff00'; ctx.fillRect(w / 2, 0, w / 2, h / 2);
          ctx.fillStyle = '#0000ff'; ctx.fillRect(0, h / 2, w / 2, h / 2);
          ctx.fillStyle = '#ffff00'; ctx.fillRect(w / 2, h / 2, w / 2, h / 2);
          return src;
        };

        // 1. Orientation + 1:1 exactness + multi-ratio downscaling (WebGL & Canvas 2D)
        const src = makeQuadrants(1920, 1080);
        const orientation = {};
        for (const mode of ['webgl', 'canvas', 'off']) {
          const c = document.createElement('canvas');
          const d = new FrameDownscaler(c, mode, { allowSoftwareWebGL: true });
          if (!d.ready) throw new Error('Downscaler not ready for ' + mode);
          d.draw(src, 1920, 1080, 1920, 1080);
          const oneToOne = {
            tl: readPixel(c, 100, 100),
            tr: readPixel(c, 1800, 100),
            bl: readPixel(c, 100, 980),
            br: readPixel(c, 1800, 980)
          };
          d.draw(src, 1920, 1080, 640, 360);
          const down = {
            w: c.width,
            h: c.height,
            tl: readPixel(c, 40, 40),
            tr: readPixel(c, c.width - 40, 40),
            bl: readPixel(c, 40, c.height - 40),
            br: readPixel(c, c.width - 40, c.height - 40)
          };
          d.dispose();
          orientation[mode] = { oneToOne, down };
        }

        // 2. 1px checkerboard & text stripes across 0.75x, 0.5x, 0.33x
        const checker = document.createElement('canvas');
        checker.width = 1920; checker.height = 1080;
        const cctx = checker.getContext('2d');
        const img = cctx.createImageData(1920, 1080);
        for (let y = 0; y < 1080; y++) {
          for (let x = 0; x < 1920; x++) {
            const v = ((x + y) & 1) ? 255 : 0;
            const i = (y * 1920 + x) * 4;
            img.data[i] = img.data[i + 1] = img.data[i + 2] = v;
            img.data[i + 3] = 255;
          }
        }
        cctx.putImageData(img, 0, 0);
        const checkerMeans = {};
        for (const [label, dw, dh] of [['0.75x', 1440, 810], ['0.5x', 960, 540], ['0.33x', 640, 360]]) {
          const c = document.createElement('canvas');
          const d = new FrameDownscaler(c, 'webgl', { allowSoftwareWebGL: true });
          d.draw(checker, 1920, 1080, dw, dh);
          const probe = document.createElement('canvas');
          probe.width = c.width; probe.height = c.height;
          const pctx = probe.getContext('2d');
          pctx.drawImage(c, 0, 0);
          const data = pctx.getImageData(20, 20, 60, 60).data;
          let sum = 0;
          for (let i = 0; i < data.length; i += 4) sum += data[i];
          checkerMeans[label] = sum / (data.length / 4);
          d.dispose();
        }

        // 3. Damaged tile update in WebGL (drawTiles)
        const tileCanvas = document.createElement('canvas');
        const tileScaler = new FrameDownscaler(tileCanvas, 'webgl', { allowSoftwareWebGL: true });
        tileScaler.draw(src, 1920, 1080, 960, 540);
        const patch = document.createElement('canvas');
        patch.width = 160; patch.height = 160;
        const patchCtx = patch.getContext('2d');
        patchCtx.fillStyle = '#00ffff'; patchCtx.fillRect(0, 0, 160, 160);
        const patchBmp = await createImageBitmap(patch);
        tileScaler.drawTiles(src, 1920, 1080, [{ x: 100, y: 100, width: 160, height: 160, bitmap: patchBmp }], 960, 540);
        patchBmp.close();
        const tileInside = readPixel(tileCanvas, 90, 90);
        const tileOutside = readPixel(tileCanvas, 400, 90);
        tileScaler.dispose();

        // 4. Failure injection + fresh canvas fallback
        const origCompile = WebGL2RenderingContext.prototype.compileShader;
        WebGL2RenderingContext.prototype.compileShader = function () {};
        let failedCallback = null;
        const brokenCanvas = document.createElement('canvas');
        const broken = new FrameDownscaler(brokenCanvas, 'webgl', {
          allowSoftwareWebGL: true,
          onFailure: (m) => { failedCallback = m; }
        });
        WebGL2RenderingContext.prototype.compileShader = origCompile;
        const brokenDraw = broken.draw(src, 1920, 1080, 960, 540);
        broken.dispose();
        const freshCanvas = document.createElement('canvas');
        const fallback = new FrameDownscaler(freshCanvas, 'canvas');
        const fallbackDraw = fallback.draw(src, 1920, 1080, 960, 540);
        const fallbackPixel = readPixel(freshCanvas, 40, 40);
        fallback.dispose();

        // 5. Context loss & restore on static source
        const lossCanvas = document.createElement('canvas');
        let restored = false;
        const lossScaler = new FrameDownscaler(lossCanvas, 'webgl', {
          allowSoftwareWebGL: true,
          onContextRestored: () => {
            restored = true;
            lossScaler.draw(src, 1920, 1080, 640, 360);
          }
        });
        lossScaler.draw(src, 1920, 1080, 640, 360);
        const gl = lossCanvas.getContext('webgl2');
        const loseExt = gl.getExtension('WEBGL_lose_context');
        loseExt.loseContext();
        await new Promise((r) => setTimeout(r, 40));
        const drawWhileLost = lossScaler.draw(src, 1920, 1080, 640, 360);
        loseExt.restoreContext();
        await new Promise((r) => setTimeout(r, 80));
        const restoredPixel = readPixel(lossCanvas, 40, 40);
        lossScaler.dispose();

        // 5b. Unrestored context loss times out and triggers one-shot fallback on a static screen
        const timeoutCanvas = document.createElement('canvas');
        let timeoutFailures = 0;
        let timeoutFailedMode = null;
        const timeoutScaler = new FrameDownscaler(timeoutCanvas, 'webgl', {
          allowSoftwareWebGL: true,
          contextLossTimeoutMs: 60,
          onFailure: (m) => { timeoutFailures++; timeoutFailedMode = m; }
        });
        timeoutScaler.draw(src, 1920, 1080, 640, 360);
        timeoutCanvas.getContext('webgl2').getExtension('WEBGL_lose_context').loseContext();
        await new Promise((r) => setTimeout(r, 140));
        const timeoutReady = timeoutScaler.ready;
        const timeoutDraw = timeoutScaler.draw(src, 1920, 1080, 640, 360);
        timeoutScaler.dispose();
        const freshAfterTimeout = document.createElement('canvas');
        const recoveredCanvas = new FrameDownscaler(freshAfterTimeout, 'canvas');
        recoveredCanvas.draw(src, 1920, 1080, 640, 360);
        const recoveredPixel = readPixel(freshAfterTimeout, 40, 40);
        recoveredCanvas.dispose();

        // 5c. Disposing during context loss cancels the timeout (no late fallback)
        const cancelCanvas = document.createElement('canvas');
        let lateFailure = false;
        const cancelScaler = new FrameDownscaler(cancelCanvas, 'webgl', {
          allowSoftwareWebGL: true,
          contextLossTimeoutMs: 50,
          onFailure: () => { lateFailure = true; }
        });
        cancelScaler.draw(src, 1920, 1080, 640, 360);
        cancelCanvas.getContext('webgl2').getExtension('WEBGL_lose_context').loseContext();
        cancelScaler.dispose();
        await new Promise((r) => setTimeout(r, 100));

        // 6. OffscreenCanvas full-resolution screenshot with viewport resize during delayed capture
        const off = new OffscreenCanvas(640, 360);
        const offScaler = new FrameDownscaler(off, 'webgl', { allowSoftwareWebGL: true });
        offScaler.draw(src, 1920, 1080, 640, 360);
        const origConvert = off.convertToBlob.bind(off);
        off.convertToBlob = async (opts) => {
          const blob = await origConvert(opts);
          await new Promise((r) => setTimeout(r, 40));
          return blob;
        };
        const shotPromise = offScaler.captureSourceBlob(640, 360);
        await new Promise((r) => setTimeout(r, 10));
        offScaler.redraw(960, 540);
        const shotBlob = await shotPromise;
        const shotBmp = await createImageBitmap(shotBlob);
        const shotSize = { w: shotBmp.width, h: shotBmp.height, afterW: off.width, afterH: off.height };
        shotBmp.close();
        offScaler.dispose();

        // 6b. direct.worker.ts triggers one-shot canvas fallback when only the auxiliary 2D context fails
        const workerBlob = new Blob([
          'let ctx2dCalls = 0;' +
          'const origGetCtx = OffscreenCanvas.prototype.getContext;' +
          'OffscreenCanvas.prototype.getContext = function(type, opts) {' +
          '  if (type === "2d" && ++ctx2dCalls === 2) return null;' +
          '  return origGetCtx.call(this, type, opts);' +
          '};' +
          'self.WebSocket = class {' +
          '  static OPEN = 1; static CLOSED = 3; static CONNECTING = 0;' +
          '  readyState = 1;' +
          '  constructor() {' +
          '    setTimeout(() => {' +
          '      this.onopen?.();' +
          '      for (let f = 0; f < 3; f++) {' +
          '        const msg = new ArrayBuffer(13);' +
          '        const v = new DataView(msg);' +
          '        v.setUint8(0, 1);' +
          '        v.setBigUint64(1, BigInt((f + 1) * 1000), true);' +
          '        this.onmessage?.({ data: msg });' +
          '      }' +
          '    }, 5);' +
          '  }' +
          '  send() {}' +
          '  close() { this.readyState = 3; }' +
          '};' +
          'self.VideoDecoder = class {' +
          '  state = "configured"; decodeQueueSize = 0;' +
          '  constructor(init) { this._out = init.output; }' +
          '  configure() {}' +
          '  decode() {' +
          '    this._out(new VideoFrame(new Uint8Array(16 * 16 * 4), { format: "RGBA", codedWidth: 16, codedHeight: 16, timestamp: 1000 }));' +
          '  }' +
          '  close() { this.state = "closed"; }' +
          '};' +
          'await import(' + JSON.stringify(location.origin + '/src/pages/desktop/screen/direct.worker.ts') + ');' +
          'self.postMessage({ type: "test-ready" });'
        ], { type: 'text/javascript' });
        const workerUrl = URL.createObjectURL(workerBlob);
        const testWorker = new Worker(workerUrl, { type: 'module' });
        const workerFallbacks = [];
        await new Promise((resolveReady, rejectReady) => {
          const timer = setTimeout(() => rejectReady(new Error('worker load timeout')), 5000);
          testWorker.onerror = (err) => { clearTimeout(timer); rejectReady(new Error(err.message)); };
          testWorker.onmessage = (e) => {
            if (e.data?.type === 'test-ready') {
              clearTimeout(timer);
              resolveReady();
            } else if (e.data?.type === 'smoothing-fallback') {
              workerFallbacks.push(e.data.failedMode);
            }
          };
        });
        const workerCanvas = new OffscreenCanvas(640, 360);
        testWorker.postMessage({
          type: 'video',
          codec: 'h264',
          canvas: workerCanvas,
          url: 'ws://127.0.0.1/api/stream/video/direct?codec=h264',
          renderMode: 'immediate',
          smoothing: 'canvas',
          displayWidth: 640,
          displayHeight: 360
        }, [workerCanvas]);
        await new Promise((r) => setTimeout(r, 150));
        testWorker.terminate();
        URL.revokeObjectURL(workerUrl);

        // 7. Magnifier sampling at right-bottom corner on downscaled backing canvas
        const magTarget = document.createElement('canvas');
        const magScaler = new FrameDownscaler(magTarget, 'webgl', { allowSoftwareWebGL: true });
        const markerSrc = makeQuadrants(1920, 1080);
        const mctx = markerSrc.getContext('2d');
        mctx.fillStyle = '#ff00ff';
        mctx.fillRect(1840, 1000, 80, 80);
        magScaler.draw(markerSrc, 1920, 1080, 960, 540);
        const mapped = mapMediaRectToBacking(
          { left: 1850, top: 1010, width: 60, height: 60 },
          { width: 1920, height: 1080 },
          getMediaSourceSize(magTarget)
        );
        const magOut = document.createElement('canvas');
        magOut.width = 180; magOut.height = 180;
        const magCtx = magOut.getContext('2d');
        magCtx.drawImage(magTarget, mapped.left, mapped.top, mapped.width, mapped.height, 0, 0, 180, 180);
        const magCenter = Array.from(magCtx.getImageData(90, 90, 1, 1).data);
        magScaler.dispose();

        // 8. Recording stays full-resolution via publishScreenMediaElement independent of presentation resize
        publishScreenMediaElement(src);
        const rec = captureRecordingSource(getScreenMediaElement(), 30);
        const recTrack = rec.stream.getVideoTracks()[0];
        const recSettings = recTrack.getSettings();
        rec.dispose();
        publishScreenMediaElement(null);

        // 9. Benchmark (20 frames each)
        const bench = {};
        for (const mode of ['off', 'canvas', 'webgl']) {
          const bc = document.createElement('canvas');
          const bd = new FrameDownscaler(bc, mode, { allowSoftwareWebGL: true });
          bd.draw(src, 1920, 1080, 960, 540);
          const t0 = performance.now();
          for (let i = 0; i < 20; i++) bd.draw(src, 1920, 1080, 960, 540);
          const downMs = (performance.now() - t0) / 20;
          bd.draw(src, 1920, 1080, 1920, 1080);
          const t1 = performance.now();
          for (let i = 0; i < 20; i++) bd.draw(src, 1920, 1080, 1920, 1080);
          const fullMs = (performance.now() - t1) / 20;
          bd.dispose();
          bench[mode] = { downMs: Number(downMs.toFixed(2)), fullMs: Number(fullMs.toFixed(2)) };
        }

        return {
          orientation,
          checkerMeans,
          tileInside,
          tileOutside,
          fallback: { brokenReady: broken.ready, failedCallback, brokenDraw, fallbackDraw, fallbackPixel },
          contextLoss: {
            drawWhileLost,
            restored,
            restoredPixel,
            timeoutFailures,
            timeoutFailedMode,
            timeoutReady,
            timeoutDraw,
            recoveredPixel,
            lateFailure
          },
          shotSize,
          workerFallbacks,
          magCenter,
          recSettings: { width: recSettings.width, height: recSettings.height },
          bench
        };
      })()`
    );

    // 1. Orientation assertions
    for (const mode of ['webgl', 'canvas', 'off']) {
      const { oneToOne, down } = report.orientation[mode];
      assert.ok(
        oneToOne.tl[0] > 240 && oneToOne.tl[1] < 15 && oneToOne.tl[2] < 15,
        `${mode} 1:1 TL red`
      );
      assert.ok(oneToOne.tr[1] > 240 && oneToOne.tr[0] < 15, `${mode} 1:1 TR green`);
      assert.ok(oneToOne.bl[2] > 240 && oneToOne.bl[0] < 15, `${mode} 1:1 BL blue`);
      assert.ok(
        oneToOne.br[0] > 240 && oneToOne.br[1] > 240 && oneToOne.br[2] < 15,
        `${mode} 1:1 BR yellow`
      );
      assert.ok(down.tl[0] > 240 && down.tl[1] < 15, `${mode} downscale TL red`);
      assert.ok(
        down.br[0] > 240 && down.br[1] > 240 && down.br[2] < 15,
        `${mode} downscale BR yellow`
      );
      if (mode === 'off') {
        assert.equal(down.w, 1920);
        assert.equal(down.h, 1080);
      } else {
        assert.equal(down.w, 640);
        assert.equal(down.h, 360);
      }
    }

    // 2. Checkerboard downscaling stays balanced near 127.5 (no column drop / moire collapse)
    for (const ratio of ['0.75x', '0.5x', '0.33x']) {
      assert.ok(
        report.checkerMeans[ratio] > 110 && report.checkerMeans[ratio] < 145,
        `checker mean at ${ratio} = ${report.checkerMeans[ratio]}`
      );
    }

    // 3. Damaged tile upload updates only the tile region (cyan inside, red outside)
    assert.ok(
      report.tileInside[0] < 20 && report.tileInside[1] > 235 && report.tileInside[2] > 235
    );
    assert.ok(
      report.tileOutside[0] > 235 && report.tileOutside[1] < 20 && report.tileOutside[2] < 20
    );

    // 4. Failure injection refuses unusable surface; fresh fallback canvas succeeds
    assert.equal(report.fallback.brokenReady, false);
    assert.equal(report.fallback.failedCallback, 'webgl');
    assert.equal(report.fallback.brokenDraw, false);
    assert.equal(report.fallback.fallbackDraw, true);
    assert.ok(report.fallback.fallbackPixel[0] > 240 && report.fallback.fallbackPixel[1] < 15);

    // 5. Context loss rejects frames until restored, times out when unrestored, and cancels on dispose
    assert.equal(report.contextLoss.drawWhileLost, false);
    assert.equal(report.contextLoss.restored, true);
    assert.ok(
      report.contextLoss.restoredPixel[0] > 240 && report.contextLoss.restoredPixel[1] < 15
    );
    assert.equal(report.contextLoss.timeoutFailures, 1);
    assert.equal(report.contextLoss.timeoutFailedMode, 'webgl');
    assert.equal(report.contextLoss.timeoutReady, false);
    assert.equal(report.contextLoss.timeoutDraw, false);
    assert.ok(
      report.contextLoss.recoveredPixel[0] > 240 && report.contextLoss.recoveredPixel[1] < 15
    );
    assert.equal(report.contextLoss.lateFailure, false);

    // 6. Full-resolution screenshot restores the latest resized viewport size (960x540), not stale 640x360
    assert.deepEqual(report.shotSize, { w: 1920, h: 1080, afterW: 960, afterH: 540 });

    // 6b. direct.worker.ts emits one-shot canvas fallback when auxiliary 2D context fails
    assert.deepEqual(report.workerFallbacks, ['canvas']);

    // 7. Magnifier samples the magenta marker at right-bottom edge
    assert.ok(report.magCenter[0] > 220 && report.magCenter[1] < 35 && report.magCenter[2] > 220);

    // 8. Recording stream keeps native 1920x1080 resolution
    assert.equal(report.recSettings.width, 1920);
    assert.equal(report.recSettings.height, 1080);

    t.diagnostic(`bench ms/frame: ${JSON.stringify(report.bench)}`);
  } finally {
    await server.close();
  }
});
