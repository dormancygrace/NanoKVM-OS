import { useCallback, type MouseEvent } from 'react';
import { useNavigate } from 'react-router-dom';

import { openConsoleWindow } from '@/lib/console-window.ts';

type Picture = { width: number; height: number };

// Opens the remote console from another page: in a window of its own. As a
// page here where such a window is no use (a phone, a tablet, a window as
// narrow as theirs) or where the browser refuses it.
export function useOpenConsole() {
  const navigate = useNavigate();
  return useCallback(
    (picture?: Picture) => {
      const windows = window.matchMedia('(min-width: 768px) and (pointer: fine)').matches;
      if (!windows || !openConsoleWindow(picture)) navigate('/screen');
    },
    [navigate]
  );
}

// The same for a link to the console. A click with a key held or another
// button stays the browser's: a new tab, a new window.
export function useConsoleLink(picture?: () => Picture | undefined) {
  const open = useOpenConsole();
  return (event: MouseEvent) => {
    if (event.button !== 0 || event.metaKey || event.ctrlKey || event.shiftKey || event.altKey)
      return;
    event.preventDefault();
    open(picture?.());
  };
}
