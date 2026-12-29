import { useAtom } from 'jotai';
import { HandIcon, MouseIcon, XIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';

import { twoFingersMoveViewAtom, viewAtom } from '@/jotai/screen.ts';

import { useTwoFingerDrag } from './use-view-zoom.ts';
import { wholeView } from './view-zoom.ts';

const button =
  'flex h-11 cursor-pointer items-center gap-1.5 border-0 bg-transparent px-2.5 text-xs text-white';

// Shown over an enlarged picture: the scale, the way back to the whole
// picture, and what two fingers do.
export const ViewZoomBar = () => {
  const { t } = useTranslation();
  const [view, setView] = useAtom(viewAtom);
  const [moveView, setMoveView] = useAtom(twoFingersMoveViewAtom);
  const { choice } = useTwoFingerDrag();
  if (view.scale === 1) return null;
  const percent = `${Math.round(view.scale * 100)}%`;

  return (
    <div
      id="view-zoom"
      className="absolute top-2 right-2 z-10 flex overflow-hidden rounded-full bg-neutral-900/80 ring-1 ring-white/20 select-none"
    >
      {choice && (
        <button type="button" className={button} onClick={() => setMoveView(!moveView)}>
          {moveView ? <HandIcon size={14} /> : <MouseIcon size={14} />}
          {t(moveView ? 'mouse.zoom.move' : 'mouse.zoom.scroll')}
        </button>
      )}
      <button
        type="button"
        className={`${button} tabular-nums`}
        aria-label={`${percent}, ${t('mouse.zoom.reset')}`}
        onClick={() => setView(wholeView)}
      >
        {percent}
        <XIcon size={14} />
      </button>
    </div>
  );
};
