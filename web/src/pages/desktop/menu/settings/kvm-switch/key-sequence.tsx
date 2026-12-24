import { useEffect, useRef, useState } from 'react';
import { Button } from 'antd';
import { CircleDotIcon, SquareIcon, XIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';

import { pressNames, SequenceRecorder } from '@/lib/kvm-keys.ts';
import { IconButton } from '@/components/ui/settings.tsx';

// The key sequence of one channel: what it is, and a button that records it from the keyboard of this page.
export const KeySequence = ({
  label,
  value,
  disabled,
  onChange
}: {
  label: string;
  value: string;
  disabled?: boolean;
  onChange: (sequence: string) => void;
}) => {
  const { t } = useTranslation();
  const [recording, setRecording] = useState(false);
  const [recorded, setRecorded] = useState('');
  const change = useRef(onChange);
  change.current = onChange;

  useEffect(() => {
    if (!recording) return;
    const recorder = new SequenceRecorder();
    const take = (event: KeyboardEvent) => {
      // Tab, Enter and Escape are keys of a sequence too while it is recorded; the button ends it by a click.
      event.preventDefault();
      event.stopImmediatePropagation();
      if (event.repeat) return;
      if (event.type === 'keydown') recorder.down(event.code);
      else recorder.up(event.code);
      setRecorded(recorder.sequence);
    };
    const end = () => {
      if (recorder.sequence) change.current(recorder.sequence);
      setRecording(false);
    };
    window.addEventListener('keydown', take, true);
    window.addEventListener('keyup', take, true);
    window.addEventListener('blur', end);
    window.addEventListener('pointerdown', end, true);
    return () => {
      window.removeEventListener('keydown', take, true);
      window.removeEventListener('keyup', take, true);
      window.removeEventListener('blur', end);
      window.removeEventListener('pointerdown', end, true);
    };
  }, [recording]);

  const presses = pressNames(recording ? recorded : value);
  return (
    <div className="flex items-center gap-2">
      <div
        aria-live="polite"
        aria-label={label}
        className="flex min-h-7 min-w-0 flex-1 flex-wrap items-center gap-1"
      >
        {presses.map((press, i) => (
          <kbd
            key={i}
            className="border-line text-fg rounded-control border px-1.5 py-0.5 text-xs whitespace-nowrap"
          >
            {press}
          </kbd>
        ))}
        {presses.length === 0 && (
          <span className="text-fg-muted text-xs">
            {t(recording ? 'settings.kvmSwitch.keys.press' : 'settings.kvmSwitch.keys.none')}
          </span>
        )}
      </div>
      <Button
        size="small"
        danger={recording}
        disabled={disabled}
        icon={recording ? <SquareIcon size={12} /> : <CircleDotIcon size={12} />}
        onClick={() => {
          // (while recording, the press on this button has ended it already)
          if (recording) return;
          setRecorded('');
          setRecording(true);
        }}
      >
        {t(recording ? 'settings.kvmSwitch.keys.stop' : 'settings.kvmSwitch.keys.record')}
      </Button>
      {value && !recording && (
        <IconButton
          label={t('settings.kvmSwitch.keys.clear')}
          icon={<XIcon size={14} />}
          disabled={disabled}
          onClick={() => onChange('')}
        />
      )}
    </div>
  );
};
