import { useEffect, useMemo, useRef, useState } from 'react';
import { useAtom, useSetAtom } from 'jotai';
import { useTranslation } from 'react-i18next';

import { getAgentModelConfig, type AgentSessionListItem } from '@/api/agent.ts';
import {
  getAgentRuntimeInstallSnapshot,
  type AgentRuntimeInstallSnapshot
} from '@/lib/agent-storage.ts';
import {
  agentConfigAtom,
  agentMessagesAtom,
  agentOverlayAtom,
  agentRunStateAtom,
  agentRuntimeStatusAtom,
  agentTakeoverStateAtom,
  agentTransportStateAtom
} from '@/jotai/agent.ts';
import { aiControlStatusAtom } from '@/jotai/ai-control.ts';
import { keyboardLockAtom } from '@/jotai/keyboard.ts';

import {
  getAgentSidebarConnectionLabel,
  getAgentSidebarMode,
  getAgentSidebarStatusColor,
  isAgentRuntimeInstalling
} from './runtime-view.ts';
import { createAgentSidebarActions, type AgentMutation } from './sidebar-actions.ts';
import {
  useAgentGatewayAutoConnect,
  useAgentGatewayEvents,
  useAgentInstallRefresh,
  useAgentInstallSnapshotSync,
  useAgentSidebarLifecycle,
  useAgentStatusRefresh
} from './sidebar-effects.ts';
import { createAgentSidebarSessionActions } from './sidebar-session-actions.ts';

// carried: the conversation this opening continues (a move from the panel or
// the page led here), '' for a new one.
export const useSidebar = ({
  carried = '',
  onCarriedTaken
}: { carried?: string; onCarriedTaken?: () => void } = {}) => {
  const { t } = useTranslation();

  const [messages, setMessages] = useAtom(agentMessagesAtom);
  const [transportState, setTransportState] = useAtom(agentTransportStateAtom);
  const [runState, setRunState] = useAtom(agentRunStateAtom);
  const [runtimeStatus, setRuntimeStatus] = useAtom(agentRuntimeStatusAtom);
  const [aiControlStatus, setAIControlStatus] = useAtom(aiControlStatusAtom);
  const [config] = useAtom(agentConfigAtom);
  const [, setTakeover] = useAtom(agentTakeoverStateAtom);
  const setOverlay = useSetAtom(agentOverlayAtom);
  const setKeyboardLock = useSetAtom(keyboardLockAtom);
  const previousInstallStateRef = useRef<{ installing: boolean; status: string }>({
    installing: false,
    status: ''
  });

  const [modelApiBase, setModelApiBase] = useState('');
  const [modelApiKey, setModelApiKey] = useState('');
  const [modelIdentifier, setModelIdentifier] = useState('');
  // a key is stored for the saved model: the key field may stay empty
  const [modelKeySet, setModelKeySet] = useState(false);
  const [isInitializing, setIsInitializing] = useState(true);
  const [isModelConfigOpen, setIsModelConfigOpen] = useState(false);
  const [isHistoryOpen, setIsHistoryOpen] = useState(false);
  const [isInstallRequestPending, setIsInstallRequestPending] = useState(false);
  const [isUninstallRequestPending, setIsUninstallRequestPending] = useState(false);
  const [isSavingModelConfig, setIsSavingModelConfig] = useState(false);
  const [isSwitchingSession, setIsSwitchingSession] = useState(false);
  const [isReleasingControl, setIsReleasingControl] = useState(false);
  const [agentMutation, setAgentMutation] = useState<AgentMutation>('none');
  const mutationRef = useRef<AgentMutation>('none');
  const mutationEpochRef = useRef(0);
  const refreshRequestSeqRef = useRef(0);
  const [isFreshConversation, setIsFreshConversation] = useState(true);
  const [isLoadingHistory, setIsLoadingHistory] = useState(false);
  const [isDeletingSession, setIsDeletingSession] = useState(false);
  const [historySessions, setHistorySessions] = useState<AgentSessionListItem[]>([]);
  const [activeSessionId, setActiveSessionId] = useState('');
  const [installSnapshot, setInstallSnapshot] = useState<AgentRuntimeInstallSnapshot | null>(() =>
    getAgentRuntimeInstallSnapshot()
  );
  const refreshStatePromiseRef = useRef<Promise<NonNullable<typeof runtimeStatus> | null> | null>(
    null
  );
  const isRuntimeMutationPending =
    agentMutation === 'runtime_install' || agentMutation === 'runtime_uninstall';
  const isControlMutationPending =
    agentMutation === 'control_grant' || agentMutation === 'control_release';
  const isSidebarMutationPending = agentMutation !== 'none';
  const isRuntimeStatusInstalling = isAgentRuntimeInstalling(runtimeStatus);
  const isSnapshotInstalling = !runtimeStatus && installSnapshot?.installing === true;
  const isRuntimeInstallActive = isRuntimeStatusInstalling || isSnapshotInstalling;
  const isInstallingRuntime = isInstallRequestPending || isRuntimeInstallActive;
  const installProgress = isRuntimeStatusInstalling
    ? (runtimeStatus?.install_progress ?? installSnapshot?.installProgress)
    : isSnapshotInstalling
      ? installSnapshot?.installProgress
      : undefined;
  const installStage = isRuntimeStatusInstalling
    ? (runtimeStatus?.install_stage ?? installSnapshot?.installStage)
    : isSnapshotInstalling
      ? installSnapshot?.installStage
      : undefined;
  const actions = createAgentSidebarActions({
    t,
    runtimeStatus,
    installSnapshot,
    modelApiBase,
    modelApiKey,
    modelIdentifier,
    modelKeySet,
    refreshStatePromiseRef,
    mutationRef,
    mutationEpochRef,
    refreshRequestSeqRef,
    setRuntimeStatus,
    setAIControlStatus,
    setMessages,
    setTakeover,
    setOverlay,
    setTransportState,
    setRunState,
    setIsModelConfigOpen,
    setIsInstallRequestPending,
    setInstallSnapshot,
    setIsSavingModelConfig,
    setIsUninstallRequestPending,
    setIsReleasingControl,
    setAgentMutation,
    setKeyboardLock
  });
  const refreshStateRef = useRef(actions.refreshState);
  refreshStateRef.current = actions.refreshState;
  const sessionActions = createAgentSidebarSessionActions({
    t,
    transportState,
    runState,
    config,
    activeSessionId,
    isFreshConversation,
    isSidebarMutationPending,
    isSwitchingSession,
    refreshState: refreshStateRef.current,
    setMessages,
    setTakeover,
    setOverlay,
    setTransportState,
    setRunState,
    setHistorySessions,
    setActiveSessionId,
    setIsFreshConversation,
    setIsHistoryOpen,
    setIsModelConfigOpen,
    setIsLoadingHistory,
    setIsDeletingSession,
    setIsSwitchingSession,
    setRuntimeStatus
  });

  useAgentGatewayEvents({
    t,
    refreshStateRef,
    setActiveSessionId,
    setTakeover,
    setMessages,
    setTransportState,
    setOverlay,
    setRunState,
    setRuntimeStatus,
    setAIControlStatus,
    setKeyboardLock
  });
  useAgentSidebarLifecycle({
    t,
    refreshStateRef,
    setActiveSessionId,
    setIsFreshConversation,
    setMessages,
    setIsInitializing,
    carried,
    onCarriedTaken,
    setTakeover,
    setOverlay,
    setTransportState,
    setRunState
  });
  useAgentInstallRefresh(isRuntimeInstallActive, refreshStateRef);
  useAgentGatewayAutoConnect({
    activeSessionId,
    runtimeStatus,
    transportState,
    // (while the chat opens, its opening connects, with the conversation it chose)
    disabled: isSidebarMutationPending || isInitializing
  });
  useAgentStatusRefresh(isRuntimeInstallActive || isSidebarMutationPending, refreshStateRef);
  useAgentInstallSnapshotSync({
    t,
    runtimeStatus,
    setInstallSnapshot,
    previousInstallStateRef,
    setMessages
  });

  // The form shows the model in use. Its key never comes back: the field stays empty and an empty
  // field keeps it. replace: opened to change the model, so the saved values replace what was typed.
  async function loadStoredModel(replace: boolean) {
    try {
      const rsp = await getAgentModelConfig();
      if (rsp.code !== 0) return;
      setModelKeySet(rsp.data.key_set === true);
      if (!rsp.data.model) return;
      setModelIdentifier((current) => (replace || !current ? rsp.data.model : current));
      setModelApiBase((current) => (replace || !current ? rsp.data.api_base : current));
    } catch {
      // the form still works: a key is then asked for
    }
  }
  useEffect(() => {
    void loadStoredModel(false);
  }, []);

  const connectionLabel = useMemo(
    () =>
      getAgentSidebarConnectionLabel(runtimeStatus, transportState, runState, isInitializing, t),
    [isInitializing, runState, runtimeStatus, t, transportState]
  );
  const statusColor = useMemo(
    () => getAgentSidebarStatusColor(runtimeStatus, transportState, runState, isInitializing),
    [isInitializing, runState, runtimeStatus, transportState]
  );
  const sidebarMode = useMemo(() => {
    if (isModelConfigOpen) {
      return 'model';
    }
    if (isHistoryOpen) {
      return 'history';
    }
    return getAgentSidebarMode(runtimeStatus, isInitializing);
  }, [isHistoryOpen, isInitializing, isModelConfigOpen, runtimeStatus]);

  return {
    activeSessionId,
    aiControlStatus,
    connectionLabel,
    handleCancelModelConfig: () => setIsModelConfigOpen(false),
    handleCloseHistory: sessionActions.handleCloseHistory,
    handleDeleteHistorySession: sessionActions.handleDeleteHistorySession,
    handleModelApiBaseChange: setModelApiBase,
    handleModelApiKeyChange: setModelApiKey,
    handleModelIdentifierChange: setModelIdentifier,
    handleNewConversation: sessionActions.handleNewConversation,
    handleReconnectGateway: sessionActions.handleReconnectGateway,
    handleOpenHistory: sessionActions.handleOpenHistory,
    handleOpenModelConfig: () => {
      setIsHistoryOpen(false);
      setIsModelConfigOpen(true);
      setModelApiKey('');
      void loadStoredModel(true);
    },
    handleSaveModelConfig: actions.handleSaveModelConfig,
    handleSelectHistorySession: sessionActions.handleSelectHistorySession,
    historySessions,
    isDeletingSession,
    isFreshConversation,
    isHistoryOpen,
    isInitializing,
    isInstallingRuntime,
    isLoadingHistory,
    isSwitchingSession,
    isUninstallingRuntime: isUninstallRequestPending,
    installProgress,
    installStage,
    isSavingModelConfig,
    isControlMutationPending,
    isRuntimeMutationPending,
    isSidebarMutationPending,
    isReleasingControl,
    messages,
    modelApiBase,
    modelApiKey,
    modelIdentifier,
    modelKeySet,
    isModelConfigOpen,
    runState,
    runtimeStatus,
    agentMutation,
    sidebarMode,
    statusColor,
    handleGrantControl: actions.handleGrantControl,
    handleInstallRuntime: actions.handleInstallRuntime,
    handleReleaseControl: actions.handleReleaseControl,
    handleUninstallRuntime: actions.handleUninstallRuntime,
    transportState,
    handleSend: sessionActions.handleSend,
    refreshRuntimeState: actions.refreshState,
    handleStop: sessionActions.handleStop
  };
};
