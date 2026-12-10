import { createElement, lazy, type ComponentProps, type ComponentType } from 'react';

// React caches rejected lazy imports. Keep successful pages stable, but let an
// explicit retry replace a failed import without reloading the desktop/session.
export function retryableLazy<T extends ComponentType<any>>(load: () => Promise<{ default: T }>) {
  let failed = false;
  let rendering = false;
  let pending: ReturnType<typeof load> | undefined;
  const request = () => (pending ??= Promise.resolve().then(load));
  const create = () =>
    lazy(async () => {
      rendering = true;
      try {
        return await request();
      } catch (error) {
        failed = true;
        throw error;
      }
    });
  let Page = create();
  function Component(props: ComponentProps<T>) {
    return createElement(Page, props);
  }
  return {
    Component,
    // A speculative failure must not poison the first open. Once rendering
    // starts, preserve its failure for the local boundary and explicit retry.
    preload() {
      const attempt = request();
      return attempt.then(
        () => undefined,
        () => {
          if (!rendering && pending === attempt) pending = undefined;
        }
      );
    },
    retry() {
      if (!failed) return;
      failed = false;
      rendering = false;
      pending = undefined;
      Page = create();
    }
  };
}

// The entry script names the build. An update removes the old chunks, so a
// page opened before it can only recover by loading the current interface.
async function interfaceUpdated() {
  const entry = document.querySelector<HTMLScriptElement>('script[type="module"][src]')?.src;
  if (!entry) return false;
  try {
    const response = await fetch(import.meta.env.BASE_URL, { cache: 'no-store' });
    if (!response.ok) return false;
    const served = new DOMParser()
      .parseFromString(await response.text(), 'text/html')
      .querySelector('script[type="module"][src]')
      ?.getAttribute('src');
    return !!served && new URL(served, document.baseURI).href !== entry;
  } catch {
    return false;
  }
}

// Retry in place, keeping the session, unless the device now serves another
// interface: then reload it.
export async function retryOrReload(retry: () => void) {
  if (await interfaceUpdated()) {
    window.location.reload();
    return;
  }
  retry();
}
