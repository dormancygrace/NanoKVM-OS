#!/usr/bin/env node
// SPDX-License-Identifier: GPL-3.0-only
// The viewer of the emulated NanoKVM (pgo/README.md, "Without a device"): browser.mjs URL CONSOLE-LINE, run by
// pgo.py --browser. Headless Chrome signs in on a fresh system (the default account, its forced new password) and
// runs the recorder's console line in the page; it stays until this program is ended.
import { spawn } from 'node:child_process';
import { randomBytes } from 'node:crypto';
import { mkdtempSync, rmSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';

const [url, line] = process.argv.slice(2);
const profile = mkdtempSync(join(tmpdir(), 'nkos-pgo-chrome-'));
const chrome = spawn(process.env.CHROME ?? 'google-chrome', [
  '--headless=new', '--no-sandbox', '--disable-gpu', '--disable-dev-shm-usage', '--no-first-run', '--no-proxy-server',
  '--ignore-certificate-errors', '--autoplay-policy=no-user-gesture-required', '--disable-background-timer-throttling',
  // The page asks the recorder on 127.0.0.1 for its steps; nobody is here to allow it.
  '--disable-features=LocalNetworkAccessChecks', `--user-data-dir=${profile}`, '--remote-debugging-port=0', 'about:blank'
], { stdio: ['ignore', 'ignore', 'pipe'] });

function end(code) {
  chrome.once('exit', () => { rmSync(profile, { recursive: true, force: true, maxRetries: 10, retryDelay: 200 }); process.exit(code); });
  if (chrome.exitCode !== null) process.exit(code);
  chrome.kill();
}
process.on('SIGTERM', () => end(0));
process.on('SIGINT', () => end(0));

const address = await new Promise((resolve, reject) => {
  let text = '';
  chrome.stderr.on('data', data => {
    text += data;
    const found = text.match(/DevTools listening on (ws:\S+)/);
    if (found) resolve(found[1]);
  });
  chrome.on('error', reject);
  chrome.on('exit', code => reject(new Error(`Chrome ended (${code}): ${text.slice(-500)}`)));
});
const socket = new WebSocket(address);
await new Promise((resolve, reject) => { socket.onopen = resolve; socket.onerror = reject; });
let next = 0;
const waiting = new Map();
socket.onmessage = event => {
  const answer = JSON.parse(event.data);
  if (!waiting.has(answer.id)) return;
  const { resolve, reject } = waiting.get(answer.id);
  waiting.delete(answer.id);
  if (answer.error) reject(new Error(answer.error.message)); else resolve(answer.result);
};
const call = (method, params = {}, sessionId) => new Promise((resolve, reject) => {
  waiting.set(++next, { resolve, reject });
  socket.send(JSON.stringify({ id: next, method, params, sessionId }));
});

const { targetId } = await call('Target.createTarget', { url: 'about:blank' });
const { sessionId } = await call('Target.attachToTarget', { targetId, flatten: true });
const run = async expression => {
  const { result, exceptionDetails } = await call('Runtime.evaluate', { expression, awaitPromise: true, returnByValue: true }, sessionId);
  if (exceptionDetails) throw new Error(exceptionDetails.exception?.description ?? exceptionDetails.text);
  return result.value;
};
await call('Page.enable', {}, sessionId);
// A page of the NanoKVM's origin without the web interface, whose own requests are no part of the load.
await call('Page.navigate', { url: `${url}/api/auth/account` }, sessionId);
for (let i = 0; await run('location.origin') !== url; i++) {
  if (i === 100) throw new Error(`${url} did not open`);
  await new Promise(resolve => setTimeout(resolve, 100));
}
const post = (path, body) => run(`fetch(${JSON.stringify(path)}, {method: 'POST', headers: {'Content-Type': 'application/json'},
  body: ${JSON.stringify(JSON.stringify(body))}}).then(r => r.json())`);
const login = await post('/api/auth/login', { username: 'admin', password: 'admin', passwordEncoding: 'plain' });
if (login.code !== 0) throw new Error(`sign-in: ${JSON.stringify(login)}`);
const password = randomBytes(18).toString('base64url');
// The second time as a confirmation, which the server asks for before some of the recorder's requests.
for (const path of ['/api/auth/password', '/api/auth/recheck']) {
  const answer = await post(path, { password, passwordEncoding: 'plain' });
  if (answer.code !== 0) throw new Error(`${path}: ${JSON.stringify(answer)}`);
}
await run(line);
