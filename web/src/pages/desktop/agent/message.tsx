import { memo } from 'react';
import clsx from 'clsx';
import { ImageIcon, SparklesIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';

import type { AgentChatMessage } from '@/jotai/agent.ts';

import { MarkdownContent } from './markdown-content.tsx';

type MessageProps = {
  message: AgentChatMessage;
};

function extractDisplayText(value: unknown): string {
  if (typeof value === 'string') {
    const normalized = normalizeLiteralEmptyText(value);
    if (!normalized) {
      return '';
    }

    try {
      const parsed = JSON.parse(normalized) as unknown;
      if (parsed && typeof parsed === 'object') {
        const record = parsed as Record<string, unknown>;
        if (typeof record.content === 'string') {
          const content = normalizeLiteralEmptyText(record.content);
          if (content) {
            return content;
          }
        }
        if (typeof record.text === 'string') {
          const text = normalizeLiteralEmptyText(record.text);
          if (text) {
            return text;
          }
        }
      }
    } catch {
      return normalized;
    }

    return normalized;
  }

  if (value && typeof value === 'object') {
    const record = value as Record<string, unknown>;
    if (typeof record.content === 'string') {
      const content = normalizeLiteralEmptyText(record.content);
      if (content) {
        return content;
      }
    }
    if (typeof record.text === 'string') {
      const text = normalizeLiteralEmptyText(record.text);
      if (text) {
        return text;
      }
    }
  }

  return '';
}

function normalizeLiteralEmptyText(value: string): string {
  const trimmed = value.trim();
  if (!trimmed) {
    return '';
  }

  const normalized = trimmed.toLowerCase();
  if (normalized === 'null' || normalized === 'undefined') {
    return '';
  }

  return trimmed;
}

function isThoughtMessage(raw: unknown): boolean {
  if (!raw || typeof raw !== 'object') {
    return false;
  }

  const payload = (raw as Record<string, unknown>).payload;
  if (!payload || typeof payload !== 'object') {
    return false;
  }

  return (payload as Record<string, unknown>).kind === 'thought';
}

// Memoised: the chat renders again with every status poll, its messages seldom change.
export const Message = memo(({ message }: MessageProps) => {
  const { t } = useTranslation();

  if (message.kind === 'status') {
    return <div className="text-fg-muted py-1 text-center text-xs">{message.text}</div>;
  }

  if (message.kind === 'error') {
    if (message.text === 'unexpected EOF') {
      return null;
    }
    return (
      <div className="border-danger/30 bg-danger/10 text-danger rounded-lg border px-3 py-2 text-sm">
        <MarkdownContent content={message.text} className="text-danger wrap-break-word" />
      </div>
    );
  }

  if (message.kind === 'tool_action') {
    const toolText =
      extractDisplayText(message.text) ||
      extractDisplayText(message.action) ||
      extractDisplayText(message.raw);

    if (!toolText) {
      return null;
    }

    return (
      <div className="border-tint/8 bg-tint/[0.03] text-fg rounded-xl border px-3 py-2 text-xs">
        <div className="text-fg-muted mb-1 flex items-center gap-2 text-[11px] tracking-wide uppercase">
          <SparklesIcon size={14} />
          <span>{t('picoclaw.message.toolAction')}</span>
        </div>
        <MarkdownContent content={toolText} className="wrap-break-word" />
      </div>
    );
  }

  if (message.kind === 'observation') {
    const observationText = extractDisplayText(message.text);
    if (!observationText && !message.imageUrl) {
      return null;
    }

    return (
      <div className="border-info/20 bg-info/10 text-fg rounded-lg border px-3 py-2 text-sm">
        <div className="text-info mb-2 flex items-center gap-2 text-xs tracking-wide uppercase">
          <ImageIcon size={14} />
          <span>{t('picoclaw.message.observation')}</span>
        </div>
        {observationText && (
          <MarkdownContent content={observationText} className="mb-2 wrap-break-word" />
        )}
        {/* Beside the screen a strip is enough; on the chat's own page this is the only view of the host. */}
        {message.imageUrl && (
          <img
            alt={t('picoclaw.message.screenshot')}
            className="max-h-44 w-full rounded-md object-cover [[data-agent-page]_&]:max-h-[70vh] [[data-agent-page]_&]:object-contain"
            src={message.imageUrl}
          />
        )}
      </div>
    );
  }

  if (message.kind === 'assistant' && isThoughtMessage(message.raw)) {
    const thoughtText = extractDisplayText(message.text);
    if (!thoughtText) {
      return null;
    }

    return (
      <div className="border-tint/5 bg-tint/[0.02] text-fg-muted rounded-xl border px-3 py-2 text-xs">
        <MarkdownContent content={thoughtText} className="wrap-break-word" />
      </div>
    );
  }

  const isUser = message.kind === 'user';
  const messageText = isUser ? message.text : extractDisplayText(message.text);

  if (!messageText) {
    return null;
  }

  return (
    <div className={clsx('flex', isUser ? 'justify-end' : 'justify-start')}>
      <div
        className={clsx(
          'max-w-[85%] rounded-2xl px-3 py-2 text-sm shadow-sm',
          isUser ? 'bg-sky-500 text-white' : 'text-fg bg-neutral-800'
        )}
      >
        <MarkdownContent content={messageText} className="wrap-break-word" />
      </div>
    </div>
  );
});
