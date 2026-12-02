import { useState } from 'react';
import { Button, Dropdown, MenuProps, Modal } from 'antd';
import {
  ArrowLeftIcon,
  EllipsisIcon,
  HistoryIcon,
  MonitorIcon,
  PanelTopIcon,
  SlidersHorizontalIcon,
  TrashIcon
} from 'lucide-react';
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
  // to the remote screen (from the page) and to the page (from the screen)
  onOpenScreen?: () => void;
  onOpenPage?: () => void;
  // a task is running: moving would end it
  moveDisabled?: boolean;
  onOpenHistory?: () => void;
  onOpenModelConfig?: () => void;
  isUninstallingRuntime?: boolean;
  onUninstallRuntime?: () => void | Promise<void>;
};

export const SidebarHeader = ({
  isCheckingRuntime,
  installed,
  runtimeReady,
  actionDisabled,
  isHistoryOpen,
  onClose,
  standalone = false,
  onOpenScreen,
  onOpenPage,
  moveDisabled = false,
  onOpenHistory,
  onOpenModelConfig,
  isUninstallingRuntime,
  onUninstallRuntime
}: SidebarHeaderProps) => {
  const { t } = useTranslation();
  const [isUninstallModalVisible, setIsUninstallModalVisible] = useState(false);
  const isRuntimeReady = runtimeReady === true;
  const isInstalled = installed !== false;
  const areActionsDisabled = actionDisabled === true;

  const handleUninstallClick = () => setIsUninstallModalVisible(true);

  const handleConfirmUninstall = () => {
    setIsUninstallModalVisible(false);
    onUninstallRuntime?.();
  };

  const moreMenuItems: MenuProps['items'] = [
    ...(onOpenPage
      ? [
          {
            key: 'open-page',
            label: <span className="text-xs">{t('picoclaw.page.open')}</span>,
            icon: <PanelTopIcon size={14} className="text-neutral-400" />,
            onClick: () => onOpenPage(),
            disabled: moveDisabled
          }
        ]
      : []),
    {
      key: 'model-config',
      label: <span className="text-xs">{t('picoclaw.model.menuLabel')}</span>,
      icon: <SlidersHorizontalIcon size={14} className="text-neutral-400" />,
      onClick: () => onOpenModelConfig?.(),
      disabled: areActionsDisabled || isUninstallingRuntime || !isInstalled
    },
    {
      type: 'divider'
    },
    {
      key: 'uninstall',
      danger: true,
      label: <span className="text-xs">{t('picoclaw.uninstall.menuLabel')}</span>,
      icon: <TrashIcon size={14} />,
      onClick: handleUninstallClick,
      disabled: areActionsDisabled || isUninstallingRuntime
    }
  ];

  return (
    <>
      <div className="flex h-12 shrink-0 items-center justify-between gap-3 pr-4 pl-2">
        {/* Left: Title */}
        <div className="flex min-w-0 items-center gap-1.5">
          <Button
            type="text"
            size="small"
            onClick={onClose}
            aria-label={t(standalone ? 'settings.back' : 'menu.collapse')}
            title={t(standalone ? 'settings.back' : 'menu.collapse')}
            className="hover:!bg-tint/[0.08] flex! items-center! justify-center! !text-neutral-400 hover:!text-neutral-200"
            icon={
              standalone ? <ArrowLeftIcon size={18} /> : <LayoutSidebarRightCollapse size={18} />
            }
          />
          {standalone && (
            <span className="truncate text-[13px] font-medium text-neutral-200">
              {t('picoclaw.title')}
            </span>
          )}
        </div>

        {/* Right: Actions */}
        <div className="flex shrink-0 items-center gap-1.5">
          {onOpenScreen && (
            <Button
              type="text"
              size="small"
              onClick={onOpenScreen}
              disabled={moveDisabled}
              aria-label={t('picoclaw.page.openScreen')}
              title={t('picoclaw.page.openScreen')}
              className="hover:!bg-tint/[0.08] flex! items-center! justify-center! !text-neutral-400 hover:!text-neutral-200"
              icon={<MonitorIcon size={14} />}
            />
          )}
          {isCheckingRuntime ? null : isInstalled ? (
            <>
              {isRuntimeReady ? (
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
                      ? '!bg-tint/[0.08] !text-neutral-200'
                      : 'hover:!bg-tint/[0.08] !text-neutral-400 hover:!text-neutral-200'
                  ].join(' ')}
                  icon={<HistoryIcon size={14} />}
                />
              ) : null}

              {/* More Menu */}
              <Dropdown
                menu={{ items: moreMenuItems }}
                trigger={['click']}
                placement="bottomRight"
                disabled={areActionsDisabled || isUninstallingRuntime}
                arrow={{ pointAtCenter: true }}
              >
                <Button
                  disabled={areActionsDisabled || isUninstallingRuntime}
                  loading={isUninstallingRuntime}
                  aria-label={t('picoclaw.moreActions')}
                  title={t('picoclaw.moreActions')}
                  icon={!isUninstallingRuntime ? <EllipsisIcon size={16} /> : undefined}
                  type="text"
                  size="small"
                  className="hover:!bg-tint/[0.08] flex! items-center! justify-center! !text-neutral-400 hover:!text-neutral-200"
                />
              </Dropdown>
            </>
          ) : null}
        </div>
      </div>

      <Modal
        title={t('picoclaw.uninstall.confirmTitle')}
        open={isUninstallModalVisible}
        onOk={handleConfirmUninstall}
        onCancel={() => setIsUninstallModalVisible(false)}
        okText={t('picoclaw.uninstall.confirmOk')}
        cancelText={t('picoclaw.uninstall.confirmCancel')}
        okButtonProps={{ danger: true }}
        width={400}
        centered
      >
        <p className="text-sm text-neutral-400">{t('picoclaw.uninstall.confirmContent')}</p>
      </Modal>
    </>
  );
};
