import { createContext, useContext, type ReactNode } from 'react';
import clsx from 'clsx';

import { MenuTooltip } from '@/components/menu-tooltip.tsx';

// The small status panels beside the menu bar: the keyboard locks and the
// host's power and disk LEDs. A row is a dot and, from the sm width up, a
// short label; below it the dot carries a one-character symbol instead.
export type LedState = 'on' | 'off' | 'unknown' | 'disabled';

// The slot decides the size: the panels beside the desktop bar have its full
// height for three readable rows; inside the touch toolbar and the phone bar
// they share a smaller one.
export type LedPanelSize = 'compact' | 'roomy';

const LedSizeContext = createContext<LedPanelSize>('compact');

type LedIndicatorProps = {
  // The whole sentence for the tooltip and assistive technology.
  description: string;
  shortLabel: string;
  symbol: string;
  state: LedState;
  // The lit dot and the symbol on it.
  onClassName?: string;
  onSymbolClassName?: string;
};

export function LedIndicator({
  description,
  shortLabel,
  symbol,
  state,
  onClassName = 'bg-emerald-400',
  onSymbolClassName = 'text-neutral-900'
}: LedIndicatorProps) {
  const roomy = useContext(LedSizeContext) === 'roomy';
  const known = state === 'on' || state === 'off';

  return (
    <MenuTooltip title={description}>
      <div
        className={clsx(
          'text-fg-muted flex items-center px-1 font-medium',
          roomy ? 'h-3 gap-1.5 text-[11px] leading-3' : 'h-[8px] gap-1 text-[8px] leading-[8px]'
        )}
        aria-label={description}
        role="img"
      >
        {/* An unknown state is a dashed ring and a switched-off keyboard a
            ring with a bar: drawn, not a glyph, so they fit the dot. */}
        <span
          aria-hidden="true"
          className={clsx(
            'box-border flex shrink-0 items-center justify-center rounded-full leading-none',
            roomy ? 'h-2.5 w-2.5 text-[8px]' : 'h-2 w-2 text-[7px]',
            known
              ? state === 'on'
                ? onClassName
                : 'bg-neutral-600'
              : clsx(
                  'border border-neutral-500',
                  state === 'unknown' ? 'border-dashed' : 'text-fg-muted'
                )
          )}
        >
          {known ? (
            <span className={clsx('sm:hidden', state === 'on' ? onSymbolClassName : 'text-fg')}>
              {symbol}
            </span>
          ) : (
            state === 'disabled' && <span className="h-px w-1 bg-current" />
          )}
        </span>
        <span className="hidden sm:inline">{shortLabel}</span>
      </div>
    </MenuTooltip>
  );
}

export function LedPanel({
  label,
  size = 'compact',
  children
}: {
  label: string;
  size?: LedPanelSize;
  children: ReactNode;
}) {
  return (
    <div
      className={clsx(
        'nanokvm-led-panel rounded-control flex h-full shrink-0 flex-col items-start justify-center bg-neutral-800/80 font-mono',
        size === 'roomy' ? 'gap-0.5' : 'w-4 gap-0.5 sm:w-10'
      )}
      aria-label={label}
      role="group"
    >
      <LedSizeContext.Provider value={size}>{children}</LedSizeContext.Provider>
    </div>
  );
}
