import { RefObject, useCallback, useEffect, useState } from 'react';
import { useAtomValue } from 'jotai';

import { menuDisabledItemsAtom } from '@/jotai/settings.ts';

interface MenuBounds {
  left: number;
  right: number;
  top: number;
  bottom: number;
}

export function useMenuBounds(
  nodeRef: RefObject<HTMLDivElement | null>,
  isMenuExpanded: boolean,
  active: boolean
): MenuBounds {
  const menuDisabledItems = useAtomValue(menuDisabledItemsAtom);
  const [menuBounds, setMenuBounds] = useState<MenuBounds>({
    left: 0,
    right: 0,
    top: 0,
    bottom: 0
  });

  const handleResize = useCallback(() => {
    if (!nodeRef.current) return;

    const elementRect = nodeRef.current.getBoundingClientRect();
    // The bar is placed in the frame of the remote screen: the window, or
    // the page's place beside the navigation (pages/overview).
    const frame = nodeRef.current.offsetParent?.getBoundingClientRect();
    const frameWidth = frame?.width ?? window.innerWidth;
    const frameHeight = frame?.height ?? window.innerHeight;
    const width = (frameWidth - elementRect.width) / 2;

    setMenuBounds({
      left: -width,
      top: -10,
      right: width,
      bottom: frameHeight - elementRect.height - 10
    });
  }, [nodeRef]);

  // Update bounds on mount and resize
  useEffect(() => {
    if (!active) return;
    handleResize();
    window.addEventListener('resize', handleResize);
    // Lazy items and the optional LED panels can change the menu width. The
    // frame changes its size without the window doing so: the navigation
    // beside it folds and unfolds.
    const observer = new ResizeObserver(handleResize);
    if (nodeRef.current) observer.observe(nodeRef.current);
    const frame = nodeRef.current?.offsetParent;
    if (frame) observer.observe(frame);

    return () => {
      window.removeEventListener('resize', handleResize);
      observer.disconnect();
    };
  }, [active, handleResize, nodeRef]);

  // Update bounds when menu items or expansion state change
  useEffect(() => {
    handleResize();
  }, [menuDisabledItems, isMenuExpanded, handleResize]);

  return menuBounds;
}
