import { useEffect, useRef, useState } from 'react';
import { Button } from 'antd';
import { useSetAtom } from 'jotai';
import { PlusIcon, SendIcon, SquareIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';

import type { AgentTransportState } from '@/jotai/agent.ts';
import { keyboardLockAtom } from '@/jotai/keyboard.ts';

import { AGENT_INPUT_KEYBOARD_LOCK_SOURCE } from './keyboard-lock.ts';

type MessageInputProps = {
  transportState: AgentTransportState;
  disabled?: boolean;
  onSend: (content: string) => boolean | void | Promise<boolean | void>;
  // A task is running: Stop takes the place of Send until it has ended.
  busy?: boolean;
  // false: the request could not be sent, and Stop can be pressed again
  onStop?: () => boolean | void;
  onNewConversation: () => void | Promise<void>;
  disableNewConversation?: boolean;
};

export const MessageInput = ({
  transportState,
  disabled,
  onSend,
  busy = false,
  onStop,
  onNewConversation,
  disableNewConversation
}: MessageInputProps) => {
  const { t } = useTranslation();
  const setKeyboardLock = useSetAtom(keyboardLockAtom);

  const [value, setValue] = useState('');
  const textareaRef = useRef<HTMLTextAreaElement | null>(null);
  const isComposingRef = useRef(false);

  // Stop was pressed: the task ends when the server says so (its tools are
  // ended first), and the button waits for that.
  const [stopping, setStopping] = useState(false);

  const isConnecting = transportState === 'connecting';
  // The next message can be written while a task runs; it is sent after it.
  const canSubmit = !disabled && !isConnecting && !busy;

  useEffect(() => {
    if (!busy) setStopping(false);
  }, [busy]);

  useEffect(() => {
    return () => {
      setKeyboardLock({ source: AGENT_INPUT_KEYBOARD_LOCK_SOURCE, locked: false });
    };
  }, [setKeyboardLock]);

  useEffect(() => {
    if (!isConnecting) {
      return;
    }

    textareaRef.current?.blur();
    setKeyboardLock({ source: AGENT_INPUT_KEYBOARD_LOCK_SOURCE, locked: false });
  }, [isConnecting, setKeyboardLock]);

  async function submit() {
    const content = value.trim();
    if (!content || !canSubmit) return;
    const sent = await onSend(content);
    if (sent !== false) {
      setValue('');
    }
  }

  return (
    <div className="relative">
      <textarea
        ref={textareaRef}
        rows={3}
        aria-label={t('picoclaw.inputPlaceholder')}
        value={value}
        disabled={disabled || isConnecting}
        placeholder={isConnecting ? '...' : t('picoclaw.inputPlaceholder')}
        onChange={(e) => setValue(e.target.value)}
        onFocus={() => setKeyboardLock({ source: AGENT_INPUT_KEYBOARD_LOCK_SOURCE, locked: true })}
        onBlur={() => setKeyboardLock({ source: AGENT_INPUT_KEYBOARD_LOCK_SOURCE, locked: false })}
        onCompositionStart={() => {
          isComposingRef.current = true;
        }}
        onCompositionEnd={() => {
          isComposingRef.current = false;
        }}
        onKeyDown={(e) => {
          const nativeEvent = e.nativeEvent as KeyboardEvent & {
            isComposing?: boolean;
            keyCode?: number;
          };
          if (isComposingRef.current || nativeEvent.isComposing || nativeEvent.keyCode === 229) {
            return;
          }
          if (e.key === 'Enter' && !e.shiftKey) {
            e.preventDefault();
            void submit();
          }
        }}
        className="border-tint/[0.08] bg-tint/[0.04] focus:border-tint/[0.15] focus:bg-tint/[0.06] box-border w-full resize-none rounded-2xl border px-4 py-3 pr-12 text-sm text-neutral-100 placeholder-neutral-600 transition-colors outline-none disabled:opacity-40"
      />
      <Button
        type="text"
        icon={<PlusIcon size={14} />}
        onClick={() => void onNewConversation()}
        disabled={disabled || disableNewConversation}
        className="!border-tint/[0.08] absolute right-11 bottom-2.5 flex! !h-7 !w-7 items-center! justify-center! !rounded-lg border!"
        aria-label={t('picoclaw.newConversation')}
        title={t('picoclaw.newConversation')}
      />
      {busy && onStop ? (
        <Button
          type="primary"
          danger
          icon={<SquareIcon size={12} fill="currentColor" />}
          loading={stopping}
          onClick={() => {
            // (waiting for the server only once it has been asked)
            if (onStop() !== false) setStopping(true);
          }}
          className="absolute right-2.5 bottom-2.5 flex! !h-7 !w-7 items-center! justify-center! !rounded-lg"
          aria-label={t('picoclaw.stop')}
          title={t('picoclaw.stop')}
        />
      ) : (
        <Button
          type="primary"
          icon={<SendIcon size={14} />}
          onClick={() => void submit()}
          disabled={!canSubmit || !value.trim()}
          className="absolute right-2.5 bottom-2.5 flex! !h-7 !w-7 items-center! justify-center! !rounded-lg"
          aria-label={t('picoclaw.send')}
          title={t('picoclaw.send')}
        />
      )}
    </div>
  );
};
