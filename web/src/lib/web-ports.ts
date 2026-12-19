const wait = (ms: number) => new Promise<void>((resolve) => setTimeout(resolve, ms));

export function webAddress(tls: boolean, port: number) {
  const target = new URL(window.location.href);
  target.protocol = tls ? 'https:' : 'http:';
  target.port = String(port);
  return target;
}

export async function reopenWebAddress(target: URL) {
  await wait(2500);
  if (target.protocol === 'http:' && window.location.protocol === 'https:') {
    // A secure page cannot fetch the plain-HTTP port.
    await wait(7500);
    window.location.assign(target.toString());
    return;
  }
  const ready = new URL('/api/network/trial/probe', target);
  const deadline = Date.now() + 30_000;
  while (Date.now() < deadline) {
    try {
      const response = await fetch(ready, {
        cache: 'no-store',
        credentials: 'omit',
        signal: AbortSignal.timeout(1500)
      });
      if (response.ok && (await response.json())?.code === 0) break;
    } catch {
      // The application is still starting.
    }
    await wait(750);
  }
  window.location.assign(target.toString());
}

export async function probeWebPort(url: URL, challenge: string) {
  const target = new URL('/api/vm/web-ports/probe', url);
  target.searchParams.set('challenge', challenge);
  const deadline = Date.now() + 30_000;
  while (Date.now() < deadline) {
    try {
      const response = await fetch(target, {
        cache: 'no-store',
        credentials: 'omit',
        signal: AbortSignal.timeout(1500)
      });
      if (response.ok) {
        const proof = await response.text();
        if (/^[0-9a-f]{32}$/.test(proof)) return proof;
      }
    } catch {
      // Firewall may still be learning the new listener.
    }
    await wait(750);
  }
  return null;
}
