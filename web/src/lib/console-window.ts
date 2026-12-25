// The remote console in a window of its own, without tabs or an address bar
// (as much of them as the browser agrees to leave out): it is resized like
// any program's window, and the picture follows.

type Size = { width: number; height: number };

// One console window for a device's pages: opened again, it is the same one.
export const consoleWindowName = 'nanokvm-screen';

const sizeKey = 'nano-kvm-console-window';
const smallest: Size = { width: 480, height: 300 };

// The size the window opens with: the one it was last given, or most of this
// display in the shape of the computer's picture. Never past the display.
export function consoleWindowSize(display: Size, picture?: Size, last?: Size): Size {
  const fit = (value: number, least: number, most: number) =>
    Math.round(Math.max(least, Math.min(value, most)));
  if (last)
    return {
      width: fit(last.width, smallest.width, display.width),
      height: fit(last.height, smallest.height, display.height)
    };
  const shape = picture && picture.width && picture.height ? picture : { width: 16, height: 9 };
  const scale = Math.min(
    (display.width * 0.8) / shape.width,
    // room for the window's own title bar
    (display.height * 0.8) / shape.height
  );
  return {
    width: fit(shape.width * scale, smallest.width, display.width),
    height: fit(shape.height * scale, smallest.height, display.height)
  };
}

export function parseSize(value: string | null): Size | undefined {
  const [width, height] = (value ?? '').split('x').map(Number);
  return width > 0 && height > 0 ? { width, height } : undefined;
}

function lastSize() {
  try {
    return parseSize(localStorage.getItem(sizeKey));
  } catch {
    return undefined;
  }
}

// Opens the console window, or brings the open one forward: its video goes on
// and its size stays. picture: the size of the computer's picture, if known.
// False when the browser refused the window.
export function openConsoleWindow(picture?: Size): boolean {
  const { availWidth, availHeight } = window.screen;
  const size = consoleWindowSize({ width: availWidth, height: availHeight }, picture, lastSize());
  const left = Math.round((availWidth - size.width) / 2);
  const top = Math.round((availHeight - size.height) / 2);
  const opened = window.open(
    `${window.location.pathname}${window.location.search}#/screen?popout=1`,
    consoleWindowName,
    `popup,width=${size.width},height=${size.height},left=${left},top=${top}`
  );
  opened?.focus();
  return opened !== null;
}

// In the console window: remembers the size it is given, for the next time.
export function rememberConsoleWindowSize(): () => void {
  if (window.name !== consoleWindowName) return () => {};
  let timer: number | undefined;
  const save = () => {
    // full screen is not a size of the window
    if (document.fullscreenElement) return;
    try {
      localStorage.setItem(sizeKey, `${window.innerWidth}x${window.innerHeight}`);
    } catch {
      /* the next window opens with the usual size */
    }
  };
  const onResize = () => {
    window.clearTimeout(timer);
    timer = window.setTimeout(save, 300);
  };
  window.addEventListener('resize', onResize);
  return () => {
    window.clearTimeout(timer);
    window.removeEventListener('resize', onResize);
  };
}
