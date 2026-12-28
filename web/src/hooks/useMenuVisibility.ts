import { useCallback, useEffect, useRef, useState } from 'react';
import { useAtom, useAtomValue, useSetAtom } from 'jotai';

import {
  getHostLedStatusVisible,
  getKeyboardLedStatusVisible,
  getMenuDisabledItems,
  getMenuDisplayMode
} from '@/lib/localstorage.ts';
import {
  hostLedStatusVisibleAtom,
  keyboardLedStatusVisibleAtom,
  menuDisabledItemsAtom,
  menuDisplayModeAtom,
  submenuOpenCountAtom
} from '@/jotai/settings.ts';

const HIDE_TIMEOUT = 5000;

interface MenuVisibilityState {
  isInitialized: boolean;
  isMenuExpanded: boolean;
  isMenuHidden: boolean;
  isMenuMoved: boolean;
  handleHovered: (hovered: boolean) => void;
  handleMoved: () => void;
  setIsMenuExpanded: (expanded: boolean) => void;
}

// docked: the bar stands beside the picture and is always shown.
export function useMenuVisibility(docked: boolean): MenuVisibilityState {
  const [menuDisplayMode, setMenuDisplayMode] = useAtom(menuDisplayModeAtom);
  const setMenuDisabledItems = useSetAtom(menuDisabledItemsAtom);
  const setKeyboardLedStatusVisible = useSetAtom(keyboardLedStatusVisibleAtom);
  const setHostLedStatusVisible = useSetAtom(hostLedStatusVisibleAtom);
  const submenuOpenCount = useAtomValue(submenuOpenCountAtom);

  const [isMenuExpanded, setIsMenuExpanded] = useState(true);
  const [isMenuMoved, setIsMenuMoved] = useState(false);
  const [isMenuHovered, setIsMenuHovered] = useState(false);
  const [isMenuHidden, setIsMenuHidden] = useState(false);
  const [isInitialized, setIsInitialized] = useState(false);

  const timerRef = useRef<ReturnType<typeof setTimeout> | null>(null);

  const startCountdown = useCallback(() => {
    if (
      docked ||
      menuDisplayMode !== 'auto' ||
      submenuOpenCount > 0 ||
      !isMenuExpanded ||
      isMenuMoved
    ) {
      return;
    }

    if (timerRef.current) {
      clearTimeout(timerRef.current);
    }

    timerRef.current = setTimeout(() => {
      setIsMenuHidden(true);
    }, HIDE_TIMEOUT);
  }, [docked, menuDisplayMode, submenuOpenCount, isMenuExpanded, isMenuMoved]);

  const stopCountdown = useCallback(() => {
    if (timerRef.current) {
      clearTimeout(timerRef.current);
      timerRef.current = null;
    }
  }, []);

  // Initialize menu settings
  useEffect(() => {
    const displayMode = getMenuDisplayMode();
    setMenuDisplayMode(displayMode);

    const items = getMenuDisabledItems();
    setMenuDisabledItems(items);

    setKeyboardLedStatusVisible(getKeyboardLedStatusVisible());
    setHostLedStatusVisible(getHostLedStatusVisible());

    setIsInitialized(true);

    return () => {
      stopCountdown();
    };
  }, [
    setMenuDisplayMode,
    setMenuDisabledItems,
    setKeyboardLedStatusVisible,
    setHostLedStatusVisible,
    stopCountdown
  ]);

  // Handle display mode changes
  useEffect(() => {
    setIsMenuHidden(false);

    if (menuDisplayMode === 'auto' && !docked) {
      startCountdown();
    } else {
      stopCountdown();
    }
  }, [docked, menuDisplayMode, startCountdown, stopCountdown]);

  // Handle hover and submenu state
  useEffect(() => {
    if (submenuOpenCount === 0 && !isMenuHovered) {
      startCountdown();
    } else {
      stopCountdown();
    }
  }, [submenuOpenCount, isMenuHovered, startCountdown, stopCountdown]);

  // The bar left the pointer behind when it moved, without a word about it.
  useEffect(() => setIsMenuHovered(false), [docked]);

  // Handle hover state
  const handleHovered = useCallback((hovered: boolean) => {
    setIsMenuHovered(hovered);
    if (hovered) {
      setIsMenuHidden(false);
    }
  }, []);

  const handleMoved = useCallback(() => {
    if (!isMenuMoved) {
      setIsMenuMoved(true);
    }
  }, [isMenuMoved]);

  return {
    isMenuExpanded,
    isMenuHidden,
    isMenuMoved,
    isInitialized,
    handleHovered,
    handleMoved,
    setIsMenuExpanded
  };
}
