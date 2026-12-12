import { Button } from 'antd';
import { ArrowLeftIcon, HistoryIcon, PanelTopIcon, SettingsIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';

import { LayoutSidebarRightCollapse } from '@/components/icons/layout-sidebar-right-collapse.tsx';

type SidebarHeaderProps = {
  isCheckingRuntime: boolean;
  installed?: boolean;
  runtimeReady?: boolean;
  actionDisabled?: boolean;
  isHistoryOpen?: boolean;
  onClose?: () => void;
  // on a page of its own: closing leads back, and the title is shown
  standalone?: boolean;
  // to the page (from the panel beside the remote screen)
  onOpenPage?: () => void;
  // a task is running: moving would end it
  moveDisabled?: boolean;
  // Absent where the chats are a list beside the conversation.
  onOpenHistory?: () => void;
  onOpenModelConfig?: () => void;
};

const iconButton =
  'hover:!bg-tint/[0.08] !text-fg-muted hover:!text-fg flex! items-center! justify-center!';

export const SidebarHeader = ({
  isCheckingRuntime,
  installed,
  runtimeReady,
  actionDisabled,
  isHistoryOpen,
  onClose,
  standalone = false,
  onOpenPage,
  moveDisabled = false,
  onOpenHistory,
  onOpenModelConfig
}: SidebarHeaderProps) => {
  const { t } = useTranslation();
  const isRuntimeReady = runtimeReady === true;
  const isInstalled = installed !== false;
  const areActionsDisabled = actionDisabled === true;

  return (
    <div className="flex h-12 shrink-0 items-center justify-between gap-3 pr-4 pl-2">
      {/* Left: Title */}
      <div className="flex min-w-0 items-center gap-1.5">
        {onClose && (
          <Button
            type="text"
            size="small"
            onClick={onClose}
            aria-label={t(standalone ? 'settings.back' : 'menu.collapse')}
            title={t(standalone ? 'settings.back' : 'menu.collapse')}
            className={iconButton}
            icon={
              standalone ? <ArrowLeftIcon size={18} /> : <LayoutSidebarRightCollapse size={18} />
            }
          />
        )}
        {standalone && onClose && (
          <span className="text-fg truncate text-[13px] font-medium">{t('picoclaw.title')}</span>
        )}
      </div>

      {/* Right: Actions */}
      <div className="flex shrink-0 items-center gap-1.5">
        {onOpenPage && (
          <Button
            type="text"
            size="small"
            onClick={onOpenPage}
            disabled={moveDisabled}
            aria-label={t('picoclaw.page.open')}
            title={t('picoclaw.page.open')}
            className={iconButton}
            icon={<PanelTopIcon size={14} />}
          />
        )}
        {isCheckingRuntime || !isInstalled ? null : (
          <>
            {isRuntimeReady && onOpenHistory ? (
              <Button
                disabled={areActionsDisabled}
                type="text"
                size="small"
                onClick={onOpenHistory}
                aria-label={t('picoclaw.history.title')}
                title={t('picoclaw.history.title')}
                className={[
                  'flex! items-center! justify-center!',
                  isHistoryOpen
                    ? '!bg-tint/[0.08] !text-fg'
                    : 'hover:!bg-tint/[0.08] !text-fg-muted hover:!text-fg'
                ].join(' ')}
                icon={<HistoryIcon size={14} />}
              />
            ) : null}
            <Button
              disabled={areActionsDisabled}
              type="text"
              size="small"
              onClick={onOpenModelConfig}
              title={t('picoclaw.model.menuLabel')}
              className={iconButton}
              icon={<SettingsIcon size={14} />}
            >
              {t('settings.title')}
            </Button>
          </>
        )}
      </div>
    </div>
  );
};
