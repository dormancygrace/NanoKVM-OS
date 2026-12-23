// Isolate preferences from the docs and from other visitors or tabs.
// Resetting the demo discards the entire virtual device.
function memoryStorage() {
  const items = new Map<string, string>();
  return {
    getItem: (name: string) => items.get(name) ?? null,
    setItem: (name: string, value: string) => items.set(name, String(value)),
    removeItem: (name: string) => items.delete(name),
    clear: () => items.clear(),
    key: (index: number) => [...items.keys()][index] ?? null,
    get length() {
      return items.size;
    }
  } satisfies Storage;
}
Object.assign(globalThis, { demoPreferences: memoryStorage(), demoSession: memoryStorage() });

void import('./main');
