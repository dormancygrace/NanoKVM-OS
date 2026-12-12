import { useEffect, useState } from 'react';

// Whether the page is shown in full screen.
export function useFullscreen() {
  const [isFullscreen, setIsFullscreen] = useState(() => !!document.fullscreenElement);

  useEffect(() => {
    const onFullscreenChange = () => {
      setIsFullscreen(!!document.fullscreenElement);
    };

    onFullscreenChange();

    document.addEventListener('fullscreenchange', onFullscreenChange);

    return () => {
      document.removeEventListener('fullscreenchange', onFullscreenChange);
    };
  }, []);

  return isFullscreen;
}

// Into full screen, with the keys a browser keeps for itself, and back.
export function toggleFullscreen() {
  if (!document.fullscreenElement) {
    const element = document.documentElement;
    void element.requestFullscreen();

    // @ts-expect-error - https://developer.mozilla.org/en-US/docs/Web/API/Keyboard/lock
    navigator.keyboard?.lock();
  } else {
    void document.exitFullscreen();

    // @ts-expect-error - https://developer.mozilla.org/en-US/docs/Web/API/Keyboard/unlock
    navigator.keyboard?.unlock();
  }
}
