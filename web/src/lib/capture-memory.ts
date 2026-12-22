// What the device said of its capture the last time this browser asked. A
// page that has just opened does not know yet whether the capture is on; on
// a device used without it, the console's panels would show for a second and
// go. Until the device answers, the page goes by what it remembers.
const key = 'nano-kvm-capture-off';

export const readCaptureOff = () => {
  try {
    return localStorage.getItem(key) === '1';
  } catch {
    return false;
  }
};

export const rememberCapture = (enabled: boolean) => {
  try {
    if (enabled) localStorage.removeItem(key);
    else localStorage.setItem(key, '1');
  } catch {
    /* asked again the next time */
  }
};

// captureOff: the capture is off, as far as the page knows. ready: the device
// has answered, and enabled is its answer; remembered: it was off the last
// time.
export const captureOff = (ready: boolean, enabled: boolean, remembered: boolean) =>
  ready ? !enabled : remembered;
