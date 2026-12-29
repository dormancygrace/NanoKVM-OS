import { useState } from 'react';
import type { JSX } from 'react';
import { Modal } from 'antd';
import {
  CircleDotIcon,
  HandIcon,
  HelpCircleIcon,
  MouseIcon,
  MousePointerClickIcon,
  MoveIcon,
  TimerIcon,
  ZoomInIcon
} from 'lucide-react';
import { useTranslation } from 'react-i18next';

import { dialogWidth } from '@/components/ui/dialog.ts';
import { MenuRow } from '@/components/ui/menu.tsx';

type GuideItem = {
  key: string;
  icon: JSX.Element;
  title: string;
  desc: string;
  diagram: JSX.Element;
};

const TouchpadArea = ({ children }: { children: JSX.Element }) => {
  const { t } = useTranslation();
  return (
    <div className="border-line rounded-control relative h-[96px] overflow-hidden border bg-neutral-950">
      <div className="border-line rounded-control absolute inset-3 border border-dashed" />
      <div className="text-fg-muted absolute top-2 left-3 text-[10px] tracking-wide uppercase">
        {t('mouse.touchpadGuide.screen')}
      </div>
      {children}
    </div>
  );
};

const SwipeDiagram = () => (
  <TouchpadArea>
    <>
      <div className="absolute top-[50px] left-[30px] h-0.5 w-[74px] bg-sky-500" />
      <div className="absolute top-[44px] left-[94px] h-3 w-3 rotate-45 border-t-2 border-r-2 border-sky-500" />
      <div className="absolute top-[43px] left-[26px] h-4 w-4 rounded-full border-2 border-sky-400 bg-neutral-900" />
      <div className="absolute top-[43px] left-[100px] h-4 w-4 rounded-full bg-sky-500" />
    </>
  </TouchpadArea>
);
const TapDiagram = () => (
  <TouchpadArea>
    <>
      <div className="absolute top-1/2 left-1/2 h-9 w-9 -translate-x-1/2 -translate-y-1/2 rounded-full border border-emerald-400/60 bg-emerald-500/10" />
      <div className="absolute top-1/2 left-1/2 h-3 w-3 -translate-x-1/2 -translate-y-1/2 rounded-full bg-emerald-400" />
    </>
  </TouchpadArea>
);
const HoldDiagram = () => (
  <TouchpadArea>
    <>
      <div className="absolute top-[46px] left-1/2 h-5 w-5 -translate-x-1/2 rounded-full bg-amber-400" />
      <div className="absolute top-[41px] left-1/2 h-8 w-8 -translate-x-1/2 rounded-full border border-amber-300/70" />
      <div className="rounded-control absolute bottom-3 left-1/2 -translate-x-1/2 bg-neutral-800 px-2 py-0.5 text-xs text-amber-200">
        1s
      </div>
    </>
  </TouchpadArea>
);
const DragDiagram = () => (
  <TouchpadArea>
    <>
      <div className="absolute top-[50px] left-[34px] h-0.5 w-[68px] bg-blue-500" />
      <div className="absolute top-[44px] left-[92px] h-3 w-3 rotate-45 border-t-2 border-r-2 border-blue-500" />
      <div className="absolute top-[42px] left-[28px] h-5 w-5 rounded-full bg-blue-500" />
      <div className="text-info rounded-control absolute top-[38px] left-[88px] bg-neutral-800 px-1.5 py-0.5 text-[10px]">
        L
      </div>
    </>
  </TouchpadArea>
);

const TwoFingersDiagram = ({ spread }: { spread: boolean }) => (
  <TouchpadArea>
    <>
      <div className="absolute top-[52px] left-1/2 h-4 w-4 -translate-x-[34px] rounded-full bg-violet-400" />
      <div className="absolute top-[52px] left-1/2 h-4 w-4 translate-x-[18px] rounded-full bg-violet-400" />
      {spread ? (
        <>
          <div className="absolute top-[56px] left-1/2 h-2.5 w-2.5 -translate-x-[52px] -rotate-45 border-t-2 border-l-2 border-violet-400" />
          <div className="absolute top-[56px] left-1/2 h-2.5 w-2.5 translate-x-[42px] rotate-45 border-t-2 border-r-2 border-violet-400" />
        </>
      ) : (
        <>
          <div className="absolute top-[38px] left-1/2 h-2.5 w-2.5 -translate-x-[31px] rotate-45 border-t-2 border-l-2 border-violet-400" />
          <div className="absolute top-[38px] left-1/2 h-2.5 w-2.5 translate-x-[21px] rotate-45 border-t-2 border-l-2 border-violet-400" />
        </>
      )}
    </>
  </TouchpadArea>
);

export const TouchpadGuide = () => {
  const { t } = useTranslation();
  const [isModalOpen, setIsModalOpen] = useState(false);
  const items: GuideItem[] = [
    {
      key: 'swipe',
      icon: <MoveIcon size={18} />,
      title: t('mouse.touchpadGuide.swipeTitle'),
      desc: t('mouse.touchpadGuide.swipeDesc'),
      diagram: <SwipeDiagram />
    },
    {
      key: 'tap',
      icon: <MousePointerClickIcon size={18} />,
      title: t('mouse.touchpadGuide.tapTitle'),
      desc: t('mouse.touchpadGuide.tapDesc'),
      diagram: <TapDiagram />
    },
    {
      key: 'hold',
      icon: <TimerIcon size={18} />,
      title: t('mouse.touchpadGuide.holdTitle'),
      desc: t('mouse.touchpadGuide.holdDesc'),
      diagram: <HoldDiagram />
    },
    {
      key: 'drag',
      icon: <HandIcon size={18} />,
      title: t('mouse.touchpadGuide.dragTitle'),
      desc: t('mouse.touchpadGuide.dragDesc'),
      diagram: <DragDiagram />
    },
    {
      key: 'scroll',
      icon: <MouseIcon size={18} />,
      title: t('mouse.touchpadGuide.scrollTitle'),
      desc: t('mouse.touchpadGuide.scrollDesc'),
      diagram: <TwoFingersDiagram spread={false} />
    },
    {
      key: 'zoom',
      icon: <ZoomInIcon size={18} />,
      title: t('mouse.touchpadGuide.zoomTitle'),
      desc: t('mouse.touchpadGuide.zoomDesc'),
      diagram: <TwoFingersDiagram spread />
    }
  ];

  return (
    <>
      <MenuRow icon={<HelpCircleIcon size={18} />} onClick={() => setIsModalOpen(true)}>
        {t('mouse.touchpadGuide.title')}
      </MenuRow>
      <Modal
        open={isModalOpen}
        title={t('mouse.touchpadGuide.title')}
        width={dialogWidth.wide}
        footer={false}
        onCancel={() => setIsModalOpen(false)}
      >
        <div className="text-fg space-y-4 pt-2">
          <div className="border-line text-fg rounded-control border bg-neutral-950/70 px-4 py-3 text-sm">
            <div className="flex items-start gap-2">
              <CircleDotIcon className="text-info mt-0.5 shrink-0" size={16} />
              <span>{t('mouse.touchpadGuide.scope')}</span>
            </div>
          </div>
          <div className="grid gap-3 sm:grid-cols-2">
            {items.map((item) => (
              <div
                key={item.key}
                className="border-line rounded-control border bg-neutral-900/80 p-3"
              >
                <div className="text-fg mb-2 flex items-center gap-2">
                  <div className="text-info rounded-control flex h-7 w-7 items-center justify-center bg-neutral-800">
                    {item.icon}
                  </div>
                  <div className="text-sm font-medium">{item.title}</div>
                </div>
                {item.diagram}
                <p className="text-fg-muted mt-2 mb-0 text-sm leading-5">{item.desc}</p>
              </div>
            ))}
          </div>
        </div>
      </Modal>
    </>
  );
};
