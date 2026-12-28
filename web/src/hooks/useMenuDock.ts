import { RefObject, useCallback, useEffect, useLayoutEffect, useRef, useState } from 'react';
import { useAtomValue } from 'jotai';

import { consoleBarSlotAtom, menuInTitleAtom } from '@/jotai/settings.ts';

const widthOf = (elements: Iterable<Element>) => {
  let width = 0;
  for (const element of elements) width += element.getBoundingClientRect().width;
  return width;
};

// Whether the console bar stands in the title of the page instead of over
// the picture: chosen in the settings, and the title is there (no full
// screen, no window of its own) and has the room.
//
// The bar moves between the two places as one node (host), so that nothing
// in it is mounted again: a recording, a browser ISO or an open dialog
// belongs to its button.
//
// The answer must be the same from either place, or the bar would jump back
// and forth at one width. So what only one of them shows is counted out:
// [data-floating-only] of the bar, [data-undocked-only] of the title.
export function useMenuDock(
  // the bar with the panels beside it
  row: RefObject<HTMLDivElement | null>,
  // its items, which scroll when they do not fit
  rail: RefObject<HTMLDivElement | null>,
  // where the bar is put over the picture
  floating: RefObject<HTMLDivElement | null>,
  active: boolean
) {
  const wanted = useAtomValue(menuInTitleAtom);
  const slot = useAtomValue(consoleBarSlotAtom);
  const [fits, setFits] = useState(false);
  // the width the bar takes in the title
  const needed = useRef(Infinity);
  const [host] = useState(() => {
    const node = document.createElement('div');
    node.style.display = 'contents';
    return node;
  });
  const possible = active && wanted && slot !== null;
  const docked = possible && fits;

  const measure = useCallback(() => {
    const items = rail.current;
    if (!slot || !row.current || !items) return;
    // A folded bar has no width: the last one stays.
    if (items.getClientRects().length > 0) {
      // What the More button shows is not counted, so that a press of it does
      // not send the bar away: the items scroll then.
      const more = items.querySelector('[data-more-button]')?.getBoundingClientRect();
      const itemsWidth = more
        ? more.right - items.getBoundingClientRect().left + items.scrollLeft
        : items.scrollWidth;
      needed.current =
        row.current.getBoundingClientRect().width -
        items.clientWidth +
        itemsWidth -
        widthOf(row.current.querySelectorAll('[data-floating-only]'));
    }
    const room =
      slot.getBoundingClientRect().width +
      widthOf(slot.parentElement?.querySelectorAll('[data-undocked-only]') ?? []);
    setFits(Math.ceil(needed.current) <= Math.floor(room));
  }, [rail, row, slot]);

  useLayoutEffect(() => {
    const place = docked ? slot : floating.current;
    if (place && host.parentNode !== place) place.append(host);
  });
  useLayoutEffect(() => () => host.remove(), [host]);

  // Every render: the items of the bar come and go with it.
  useLayoutEffect(() => {
    if (!possible) return;
    measure();
    const observer = new ResizeObserver(measure);
    observer.observe(slot);
    if (row.current) observer.observe(row.current);
    for (const item of rail.current?.children ?? []) observer.observe(item);
    return () => observer.disconnect();
  });

  // The items the More button brings are at the end.
  const revealEnd = useCallback(() => {
    const items = rail.current;
    items?.scrollTo({ left: items.scrollWidth, behavior: 'smooth' });
  }, [rail]);
  useEffect(() => {
    rail.current?.scrollTo({ left: 0 });
  }, [docked, rail]);

  return { docked, host, revealEnd };
}
