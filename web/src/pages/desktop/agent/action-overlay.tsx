import { useEffect, useState } from 'react';
import { useAtomValue } from 'jotai';
import { useTranslation } from 'react-i18next';

import { layer } from '@/lib/layers.ts';
import { agentOverlayAtom, agentTakeoverStateAtom } from '@/jotai/agent.ts';

type ScreenRect = {
  left: number;
  top: number;
  width: number;
  height: number;
};

export const ActionOverlay = () => {
  const { t } = useTranslation();
  const overlay = useAtomValue(agentOverlayAtom);
  const takeover = useAtomValue(agentTakeoverStateAtom);
  const [rect, setRect] = useState<ScreenRect | null>(null);

  useEffect(() => {
    const screen = document.getElementById('screen');
    if (!screen) {
      setRect(null);
      return;
    }

    const updateRect = () => {
      const bounds = screen.getBoundingClientRect();
      setRect({
        left: bounds.left,
        top: bounds.top,
        width: bounds.width,
        height: bounds.height
      });
    };

    updateRect();

    const observer = new ResizeObserver(updateRect);
    observer.observe(screen);
    window.addEventListener('resize', updateRect);
    window.addEventListener('scroll', updateRect, true);

    return () => {
      observer.disconnect();
      window.removeEventListener('resize', updateRect);
      window.removeEventListener('scroll', updateRect, true);
    };
  }, [takeover.active]);

  if (!takeover.active || !overlay.visible || !rect || rect.width <= 0 || rect.height <= 0) {
    return null;
  }

  return (
    <div
      className="fixed"
      style={{
        zIndex: layer.agentAction,
        left: Math.max(0, rect.left) + 12,
        top: Math.max(0, rect.top) + 12
      }}
    >
      <div className="text-fg ring-info/30 rounded-full bg-neutral-950/85 px-3 py-1 text-xs shadow-lg ring-1">
        {overlay.message || t('picoclaw.overlay.locked')}
      </div>
    </div>
  );
};
