import { useEffect, useRef, useState } from 'react';
import { Button, Modal } from 'antd';
import { useSetAtom } from 'jotai';
import { PlusIcon, RefreshCwIcon, ShieldCheckIcon, ShieldOffIcon, WifiOffIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';
import { useLocation, useNavigate } from 'react-router-dom';

import { closeGateway } from '@/api/agent-gateway.ts';
import { agentChatOpenAtom } from '@/jotai/agent.ts';
import { useMediaQuery } from '@/hooks/useMediaQuery.ts';
import { Spinner } from '@/components/ui/spinner.tsx';

import { handoffOf, handoffState, type Handoff } from './handoff.ts';
import { MessageInput } from './message-input.tsx';
import { MessageList } from './message-list.tsx';
import { canConnectGateway, deriveAgentControlViewModel } from './runtime-view.ts';
import { SidebarHeader } from './sidebar-header.tsx';
import { SidebarHistory } from './sidebar-history.tsx';
import { SidebarInstall } from './sidebar-install.tsx';
import { SidebarModelConfig } from './sidebar-model-config.tsx';
import { ToolConfirm } from './tool-confirm.tsx';
import { useToolQuestions } from './tool-questions.ts';
import { useSidebar } from './use-sidebar.ts';

// The chat with the assistant. Beside the remote screen it is a panel that
// closes (no props). On its own page (pages/agent) onClose is the way out.
// page without onClose: the page is among the others, beside the navigation,
// which is the way out and names it. A page wide enough has the chats as a
// list at the left of the conversation; elsewhere they are a view of their
// own behind the History button.
export const Sidebar = ({
  onClose,
  page = onClose !== undefined
}: {
  onClose?: () => void;
  page?: boolean;
} = {}) => {
  const { t } = useTranslation();
  const navigate = useNavigate();
  const location = useLocation();
  // The conversation the navigation that led here carries, read once: this
  // opening continues it. The navigation's state is emptied on arrival,
  // before any of the opening's work (a release, the runtime's status, the
  // socket): a user who leaves while the chat is still opening and steps back
  // later, or reloads, does not take the same conversation up a second time.
  const [carried] = useState(() => handoffOf(location.state));
  const arrival = useRef({ carried, navigate, path: location.pathname + location.search });
  useEffect(() => {
    const { carried, navigate, path } = arrival.current;
    if (carried) navigate(path, { replace: true, state: null });
  }, []);
  const [modal, contextHolder] = Modal.useModal();
  const setIsChatOpen = useSetAtom(agentChatOpenAtom);
  const {
    connectionLabel,
    isInitializing,
    sidebarMode,
    handleCancelModelConfig,
    handleCloseHistory,
    handleDeleteHistorySession,
    handleModelApiBaseChange,
    handleModelApiKeyChange,
    handleModelIdentifierChange,
    handleNewConversation,
    handleOpenHistory,
    loadHistorySessions,
    handleOpenModelConfig,
    handleReconnectGateway,
    handleSaveModelConfig,
    handleSelectHistorySession,
    historySessions,
    aiControlStatus,
    activeSessionId,
    isDeletingSession,
    isFreshConversation,
    isHistoryOpen,
    isInstallingRuntime,
    isLoadingHistory,
    isSwitchingSession,
    isSavingModelConfig,
    isControlMutationPending,
    isRuntimeMutationPending,
    isSidebarMutationPending,
    isReleasingControl,
    modelApiBase,
    modelApiKey,
    modelIdentifier,
    modelKeySet,
    isModelConfigOpen,
    runState,
    transportState,
    messages,
    runtimeStatus,
    handleInstallRuntime,
    isUninstallingRuntime,
    handleUninstallRuntime,
    handleSend,
    handleStop,
    handleGrantControl,
    handleReleaseControl
  } = useSidebar({ carried });
  useToolQuestions();
  // The chats beside the conversation: read when the assistant is ready, when
  // another chat is taken up and when a run ends (a new chat got its title,
  // an old one its date).
  const roomy = useMediaQuery('(min-width: 1100px)');
  const listed = page && roomy;
  const ready = runtimeStatus?.ready === true;
  const reload = useRef(loadHistorySessions);
  reload.current = loadHistorySessions;
  useEffect(() => {
    if (listed && ready && runState !== 'busy') void reload.current();
  }, [listed, ready, activeSessionId, runState]);
  // The view of all the chats is for where there is no list: a window that
  // was widened with it open has the list now, and nothing to close it with.
  const closeHistory = useRef(handleCloseHistory);
  closeHistory.current = handleCloseHistory;
  useEffect(() => {
    if (listed && isHistoryOpen) closeHistory.current();
  }, [listed, isHistoryOpen]);
  const runtimeError = runtimeStatus?.last_error;
  const controlView = deriveAgentControlViewModel({
    aiControlStatus,
    runtimeStatus,
    isReleasingControl,
    t
  });
  const controlActionPending = controlView.isActionPending || isControlMutationPending;
  const actionBusy = isSidebarMutationPending || controlView.isTransitioning;
  const canUseGateway = canConnectGateway(runtimeStatus);
  const isGatewayConnected = canUseGateway && transportState === 'connected';
  const isGatewayConnecting = canUseGateway && transportState === 'connecting';
  const showsConversation =
    !['loading', 'install', 'model', 'history'].includes(sidebarMode) &&
    runtimeStatus?.ready === true &&
    isGatewayConnected;
  const controlIconClass =
    controlView.severity === 'success'
      ? 'text-active'
      : controlView.severity === 'warning'
        ? 'text-warning'
        : controlView.severity === 'info'
          ? 'text-info'
          : 'text-fg-muted';

  const handleToggleControl = async () => {
    if (isRuntimeMutationPending || isSavingModelConfig || isUninstallingRuntime) {
      return;
    }
    if (controlView.primaryAction === 'release') {
      await handleReleaseControl();
      return;
    }
    if (controlView.primaryAction !== 'grant') {
      return;
    }
    if (controlView.mode !== 'mcp') {
      await handleGrantControl();
      return;
    }
    modal.confirm({
      title: t('picoclaw.control.grantConfirmTitle', {
        defaultValue: 'Switch device control to ZeroClaw?'
      }),
      content: t('picoclaw.control.grantConfirmDesc', {
        defaultValue: 'External MCP device writes will be interrupted.'
      }),
      okText: t('picoclaw.control.grant', { defaultValue: 'Grant control' }),
      cancelText: t('picoclaw.start.enableConfirmCancel'),
      onOk: handleGrantControl
    });
  };

  // To the page or back to the panel: a conversation that has begun goes along.
  const move = (go: (carry?: Handoff) => void) =>
    go(isFreshConversation || !activeSessionId ? undefined : handoffState(activeSessionId));

  const handleCloseSidebar = () => {
    if (onClose) {
      // Leaving the page takes the chat off the screen, which closes its
      // connection. Closing it here first would leave the chat a moment in
      // which it reconnects, only to be closed again.
      onClose();
      return;
    }
    void closeGateway();
    setIsChatOpen(false);
  };

  const runtimeHasStarted = runtimeStatus?.ready === true || runtimeStatus?.status === 'ready';
  const shouldShowControlStatusBar =
    (runtimeHasStarted || isReleasingControl) && sidebarMode !== 'loading';

  const controlStatusBar =
    runtimeStatus && shouldShowControlStatusBar ? (
      <div className="border-tint/[0.06] flex shrink-0 items-center justify-between gap-3 border-b px-3 py-2.5">
        <div className="min-w-0 text-xs">
          <div className="text-fg flex min-w-0 items-center gap-2">
            {controlView.isTransitioning ? (
              <Spinner size={14} className={`shrink-0 ${controlIconClass}`} />
            ) : controlView.canDeviceWrite ? (
              <ShieldCheckIcon size={14} className={`shrink-0 ${controlIconClass}`} />
            ) : (
              <ShieldOffIcon size={14} className={`shrink-0 ${controlIconClass}`} />
            )}
            <span className="truncate font-medium">{controlView.label}</span>
          </div>
          <div className="text-fg-muted mt-0.5 line-clamp-2 max-w-[240px] leading-4 [[data-agent-page]_&]:max-w-none">
            {controlView.description}
          </div>
        </div>
        {controlView.primaryAction !== 'none' || controlView.isActionPending ? (
          <Button
            size="small"
            type={controlView.canDeviceWrite ? 'default' : 'primary'}
            loading={controlActionPending}
            disabled={
              controlView.isTransitioning ||
              isRuntimeMutationPending ||
              isSavingModelConfig ||
              isUninstallingRuntime
            }
            onClick={() => void handleToggleControl()}
            className="min-w-[92px] shrink-0"
          >
            {controlView.primaryActionLabel}
          </Button>
        ) : (
          <Button size="small" disabled className="min-w-[92px] shrink-0">
            {controlView.primaryActionLabel}
          </Button>
        )}
      </div>
    ) : null;

  return (
    <aside
      data-agent-sidebar="true"
      className="agent-sidebar-scrollbar bg-panel flex h-full min-h-0 w-full flex-col overflow-x-hidden"
    >
      {contextHolder}
      {/* Header */}
      <SidebarHeader
        isCheckingRuntime={isInitializing}
        installed={runtimeStatus?.installed}
        actionDisabled={actionBusy}
        runtimeReady={runtimeStatus?.ready}
        onClose={page && !onClose ? undefined : handleCloseSidebar}
        standalone={page}
        moveDisabled={runState === 'busy'}
        onOpenPage={
          page
            ? undefined
            : () =>
                move((carry) => {
                  // (the chat is on its page now: the screen does not open it again by itself)
                  setIsChatOpen(false);
                  navigate('/agent', { state: carry });
                })
        }
        isHistoryOpen={isHistoryOpen}
        onOpenHistory={listed ? undefined : isHistoryOpen ? handleCloseHistory : handleOpenHistory}
        onOpenModelConfig={handleOpenModelConfig}
      />

      {/* Divider */}
      <div className="bg-tint/[0.06] h-px" />
      {controlStatusBar}

      {/* Body */}
      <div className="flex min-h-0 flex-1">
        {listed && ready && (
          <div className="border-tint/[0.06] flex w-64 shrink-0 flex-col border-r">
            <div className="px-3 pt-3">
              <Button
                block
                icon={<PlusIcon size={14} />}
                disabled={isFreshConversation || actionBusy || !isGatewayConnected}
                onClick={() => void handleNewConversation()}
              >
                {t('picoclaw.newConversation')}
              </Button>
            </div>
            <SidebarHistory
              compact
              sessions={historySessions}
              activeSessionId={isFreshConversation ? undefined : activeSessionId}
              isLoading={isLoadingHistory}
              isDeleting={isDeletingSession}
              isSwitching={isSwitchingSession || actionBusy}
              onSelect={handleSelectHistorySession}
              onDelete={handleDeleteHistorySession}
            />
          </div>
        )}
        <div className="flex min-h-0 min-w-0 flex-1 flex-col">
          {sidebarMode === 'loading' ? (
            <div className="flex flex-1 flex-col items-center pt-10">
              <div className="flex flex-col items-center gap-3">
                <Spinner className="text-fg-muted" size={22} />
                <span className="text-fg-muted text-xs">{connectionLabel}</span>
              </div>
            </div>
          ) : sidebarMode === 'install' ? (
            <SidebarInstall
              disabled={actionBusy}
              isInstalling={isInstallingRuntime}
              onInstall={handleInstallRuntime}
            />
          ) : sidebarMode === 'model' ? (
            <SidebarModelConfig
              apiBase={modelApiBase}
              apiKey={modelApiKey}
              disabled={actionBusy}
              isSaving={isSavingModelConfig}
              modelIdentifier={modelIdentifier}
              modelName={runtimeStatus?.model_name}
              keySet={modelKeySet}
              onApiBaseChange={handleModelApiBaseChange}
              onApiKeyChange={handleModelApiKeyChange}
              onModelIdentifierChange={handleModelIdentifierChange}
              onSave={handleSaveModelConfig}
              onCancel={handleCancelModelConfig}
              showCancel={isModelConfigOpen}
              isUninstalling={isUninstallingRuntime}
              onUninstall={runtimeStatus?.installed !== false ? handleUninstallRuntime : undefined}
            />
          ) : sidebarMode === 'history' ? (
            <SidebarHistory
              sessions={historySessions}
              activeSessionId={activeSessionId}
              isLoading={isLoadingHistory}
              isDeleting={isDeletingSession}
              isSwitching={isSwitchingSession || actionBusy}
              onSelect={handleSelectHistorySession}
              onDelete={handleDeleteHistorySession}
            />
          ) : (
            <>
              {!runtimeStatus?.ready ? (
                <div className="flex flex-1 flex-col items-center px-6 pt-10 pb-6 text-center">
                  <div className="flex flex-col items-center gap-4">
                    <div className="border-tint/[0.08] bg-tint/[0.04] mb-5 flex h-12 w-12 items-center justify-center rounded-2xl border">
                      <WifiOffIcon className="text-warning" size={22} />
                    </div>
                    <div>
                      <h3 className="text-fg mb-1 text-sm font-medium">{connectionLabel}</h3>
                      {runtimeError && (
                        <p className="text-danger mt-2 max-w-[280px] text-xs leading-5 wrap-break-word">
                          {runtimeError}
                        </p>
                      )}
                    </div>
                  </div>
                </div>
              ) : !canUseGateway ? (
                <div className="flex flex-1 flex-col items-center px-6 pt-10 pb-6 text-center">
                  <div className="flex flex-col items-center gap-4">
                    <div className="border-tint/[0.08] bg-tint/[0.04] mb-5 flex h-12 w-12 items-center justify-center rounded-2xl border">
                      <ShieldOffIcon className="text-warning" size={22} />
                    </div>
                    <div>
                      <h3 className="text-fg mb-1 text-sm font-medium">{connectionLabel}</h3>
                      <p className="text-fg-muted max-w-[280px] text-xs leading-5">
                        {controlView.mode === 'mcp'
                          ? t('picoclaw.connection.runtime.readyBlockedByMCP', {
                              defaultValue:
                                'The runtime is running, but external MCP currently controls device input.'
                            })
                          : t('picoclaw.connection.runtime.readyWithoutControl', {
                              defaultValue:
                                'The runtime is running. Grant ZeroClaw device control before reconnecting.'
                            })}
                      </p>
                    </div>
                  </div>
                </div>
              ) : !isGatewayConnected ? (
                <div className="flex flex-1 flex-col items-center px-6 pt-10 pb-6 text-center">
                  <div className="flex flex-col items-center gap-4">
                    <div className="border-tint/[0.08] bg-tint/[0.04] mb-5 flex h-12 w-12 items-center justify-center rounded-2xl border">
                      {isGatewayConnecting ? (
                        <Spinner className="text-info" size={22} />
                      ) : (
                        <WifiOffIcon className="text-warning" size={22} />
                      )}
                    </div>
                    <div>
                      <h3 className="text-fg mb-1 text-sm font-medium">{connectionLabel}</h3>
                      <p className="text-fg-muted text-xs">
                        {t('picoclaw.connection.transport.reconnectDescription')}
                      </p>
                    </div>
                    <Button
                      type="primary"
                      icon={<RefreshCwIcon size={14} />}
                      loading={isGatewayConnecting}
                      disabled={isGatewayConnecting || actionBusy}
                      onClick={() => void handleReconnectGateway()}
                    >
                      {t('picoclaw.connection.transport.reconnect')}
                    </Button>
                  </div>
                </div>
              ) : (
                <>
                  <MessageList messages={messages} runState={runState} />
                  <ToolConfirm />
                  <div className="border-tint/[0.06] border-t px-3 pt-3 pb-3">
                    <MessageInput
                      transportState={transportState}
                      disabled={actionBusy}
                      onSend={handleSend}
                      busy={runState === 'busy'}
                      onStop={handleStop}
                      onNewConversation={handleNewConversation}
                      disableNewConversation={isFreshConversation || actionBusy}
                    />
                  </div>
                </>
              )}
            </>
          )}
          {/* (the conversation shows the question above its input; any other view, at its foot) */}
          {!showsConversation && <ToolConfirm />}
        </div>
      </div>
    </aside>
  );
};
