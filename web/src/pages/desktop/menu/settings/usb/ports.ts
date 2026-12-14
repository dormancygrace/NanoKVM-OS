import type { SerialPort } from '@/api/hid-backend.ts';

// The ports to choose from for one function: free ones and the one this function already has; a port in use
// by another function stays in the list, marked, but cannot be picked.
export function portOptions(ports: SerialPort[], current: string, ownOwners: string[]) {
  const seen = new Set<string>();
  const options = ports.map((port) => {
    seen.add(port.device);
    const own = ownOwners.includes(port.owner);
    return {
      value: port.device,
      port,
      disabled: Boolean(port.owner) && !own,
      busy: Boolean(port.owner) && !own
    };
  });
  // a port that is configured and not present (a cable that is not there) stays choosable as it is
  if (current && !seen.has(current)) {
    options.unshift({
      value: current,
      port: { device: current, present: false, owner: '', hold: '', external: '' },
      disabled: false,
      busy: false
    });
  }
  return options;
}
