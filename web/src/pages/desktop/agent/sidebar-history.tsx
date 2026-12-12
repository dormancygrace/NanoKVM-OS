import { useMemo, useState } from 'react';
import { Button, Modal } from 'antd';
import { Clock3Icon, MessageSquareTextIcon, Trash2Icon } from 'lucide-react';
import { useTranslation } from 'react-i18next';

import type { AgentSessionListItem } from '@/api/agent.ts';

type SidebarHistoryProps = {
  sessions: AgentSessionListItem[];
  activeSessionId?: string;
  isLoading: boolean;
  isDeleting: boolean;
  isSwitching?: boolean;
  onSelect: (sessionId: string) => void | Promise<void>;
  onDelete: (sessionId: string) => void | Promise<void>;
  // As the list beside the conversation: a row is a title and its date.
  compact?: boolean;
};

function formatSessionTime(value: string) {
  const date = new Date(value);
  if (Number.isNaN(date.getTime())) {
    return '';
  }

  return new Intl.DateTimeFormat(undefined, {
    month: 'short',
    day: 'numeric',
    hour: '2-digit',
    minute: '2-digit'
  }).format(date);
}

export const SidebarHistory = ({
  sessions,
  activeSessionId,
  isLoading,
  isDeleting,
  isSwitching,
  onSelect,
  onDelete,
  compact = false
}: SidebarHistoryProps) => {
  const { t } = useTranslation();
  const [pendingDelete, setPendingDelete] = useState<AgentSessionListItem | null>(null);

  const content = useMemo(() => {
    // (a list that is shown keeps its rows while it is read again)
    if (isLoading && (!compact || sessions.length === 0)) {
      return (
        <div className="text-fg-muted flex flex-1 items-center justify-center px-6 text-sm">
          {t('picoclaw.history.loading')}
        </div>
      );
    }

    if (sessions.length === 0) {
      return (
        <div className="flex flex-1 flex-col items-center justify-center gap-2 px-6 text-center">
          <Clock3Icon size={18} className="text-fg-muted" />
          <span className="text-fg-muted text-sm">{t('picoclaw.history.emptyTitle')}</span>
          <span className="text-fg-muted text-xs">{t('picoclaw.history.emptyDescription')}</span>
        </div>
      );
    }

    return (
      <div className="agent-sidebar-scrollbar box-border flex min-h-0 w-full flex-1 flex-col overflow-x-hidden overflow-y-auto px-3 py-3">
        <div
          className={['box-border w-full max-w-full', compact ? 'space-y-1' : 'space-y-2'].join(
            ' '
          )}
        >
          {sessions.map((session) => {
            const isActive = session.id === activeSessionId;
            return (
              <div
                key={session.id}
                role="button"
                tabIndex={isSwitching ? -1 : 0}
                onClick={() => {
                  if (isSwitching) {
                    return;
                  }
                  void onSelect(session.id);
                }}
                onKeyDown={(event) => {
                  if (isSwitching) {
                    return;
                  }
                  if (event.key === 'Enter' || event.key === ' ') {
                    event.preventDefault();
                    void onSelect(session.id);
                  }
                }}
                className={[
                  'group box-border flex w-full cursor-pointer items-start gap-3 border text-left transition-colors',
                  compact ? 'rounded-lg px-2.5 py-2' : 'rounded-2xl px-3 py-3',
                  isSwitching ? 'pointer-events-none opacity-60' : '',
                  isActive
                    ? 'border-info/30 bg-info/10'
                    : 'border-tint/[0.06] bg-tint/[0.03] hover:border-tint/[0.1] hover:bg-tint/[0.05]'
                ].join(' ')}
              >
                {!compact && (
                  <div className="bg-tint/[0.05] text-fg-muted mt-0.5 flex h-8 w-8 shrink-0 items-center justify-center rounded-xl">
                    <MessageSquareTextIcon size={16} />
                  </div>
                )}
                <div className="min-w-0 flex-1">
                  <div className="flex items-start justify-between gap-3">
                    <div className="min-w-0 flex-1">
                      <div className="text-fg truncate text-sm font-medium">{session.title}</div>
                      {!compact && (
                        <div className="text-fg-muted mt-1 line-clamp-2 text-xs leading-5">
                          {session.preview}
                        </div>
                      )}
                    </div>
                    <Button
                      type="text"
                      size="small"
                      danger
                      disabled={isDeleting || isSwitching}
                      aria-label={t('picoclaw.history.deleteConfirmTitle')}
                      title={t('picoclaw.history.deleteConfirmTitle')}
                      icon={<Trash2Icon size={14} />}
                      className={[
                        '!text-fg-muted hover:!bg-danger/10 hover:!text-danger !mt-0.5 hidden! items-center! justify-center!',
                        isActive ? '' : 'group-focus-within:inline-flex! group-hover:inline-flex!'
                      ].join(' ')}
                      onClick={(event) => {
                        event.preventDefault();
                        event.stopPropagation();
                        setPendingDelete(session);
                      }}
                    />
                  </div>
                  <div
                    className={[
                      'text-fg-muted flex items-center gap-3 text-[11px]',
                      compact ? 'mt-0.5' : 'mt-2'
                    ].join(' ')}
                  >
                    <span>{formatSessionTime(session.updated)}</span>
                    {!compact && (
                      <span>
                        {t('picoclaw.history.messageCount', { count: session.message_count })}
                      </span>
                    )}
                  </div>
                </div>
              </div>
            );
          })}
        </div>
      </div>
    );
  }, [activeSessionId, compact, isDeleting, isLoading, isSwitching, onSelect, sessions, t]);

  return (
    <>
      <div className="flex min-h-0 flex-1 flex-col">{content}</div>
      <Modal
        centered
        open={pendingDelete !== null}
        title={t('picoclaw.history.deleteConfirmTitle')}
        okText={t('picoclaw.history.deleteConfirmOk')}
        cancelText={t('picoclaw.history.deleteConfirmCancel')}
        okButtonProps={{ danger: true, loading: isDeleting }}
        onOk={() => {
          if (!pendingDelete) {
            return;
          }
          void Promise.resolve(onDelete(pendingDelete.id)).finally(() => setPendingDelete(null));
        }}
        onCancel={() => setPendingDelete(null)}
      >
        <p className="text-fg-muted text-sm">
          {t('picoclaw.history.deleteConfirmContent', { title: pendingDelete?.title || '' })}
        </p>
      </Modal>
    </>
  );
};
