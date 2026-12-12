import type { Dispatch, SetStateAction } from 'react';
import type { TFunction } from 'i18next';

import {
  agentGateway,
  closeGateway,
  connectGateway,
  sendChatMessage,
  sendStopMessage
} from '@/api/agent-gateway.ts';
import {
  deleteAgentSession,
  getAgentSession,
  listAgentSessions,
  type AgentSessionListItem
} from '@/api/agent.ts';
import { generateUUIDv4 } from '@/lib/agent-gateway.ts';
import type {
  AgentChatMessage,
  AgentConfigState,
  AgentOverlayState,
  AgentRunState,
  AgentRuntimeStatus,
  AgentTakeoverState,
  AgentTransportState
} from '@/jotai/agent.ts';

import { createErrorMessage, createStatusMessage, HIDDEN_OVERLAY } from './message-utils.ts';
import { canConnectGateway } from './runtime-view.ts';
import type { AgentRefreshOptions } from './sidebar-actions.ts';

type RuntimeStatusSetter = Dispatch<SetStateAction<AgentRuntimeStatus | null>>;
type MessageSetter = Dispatch<SetStateAction<AgentChatMessage[]>>;
type TakeoverSetter = Dispatch<SetStateAction<AgentTakeoverState>>;

type AgentSidebarSessionActionOptions = {
  t: TFunction;
  transportState: AgentTransportState;
  runState: AgentRunState;
  config: AgentConfigState;
  activeSessionId: string;
  isFreshConversation: boolean;
  isSidebarMutationPending: boolean;
  isSwitchingSession: boolean;
  refreshState: (options?: AgentRefreshOptions) => Promise<AgentRuntimeStatus | null>;
  setMessages: MessageSetter;
  setTakeover: TakeoverSetter;
  setOverlay: Dispatch<SetStateAction<AgentOverlayState>>;
  setTransportState: Dispatch<SetStateAction<AgentTransportState>>;
  setRunState: Dispatch<SetStateAction<AgentRunState>>;
  setHistorySessions: Dispatch<SetStateAction<AgentSessionListItem[]>>;
  setActiveSessionId: Dispatch<SetStateAction<string>>;
  setIsFreshConversation: Dispatch<SetStateAction<boolean>>;
  setIsHistoryOpen: Dispatch<SetStateAction<boolean>>;
  setIsModelConfigOpen: Dispatch<SetStateAction<boolean>>;
  setIsLoadingHistory: Dispatch<SetStateAction<boolean>>;
  setIsDeletingSession: Dispatch<SetStateAction<boolean>>;
  setIsSwitchingSession: Dispatch<SetStateAction<boolean>>;
  setRuntimeStatus: RuntimeStatusSetter;
};

export function createAgentSidebarSessionActions(options: AgentSidebarSessionActionOptions) {
  const {
    t,
    transportState,
    runState,
    config,
    activeSessionId,
    isFreshConversation,
    isSidebarMutationPending,
    isSwitchingSession,
    refreshState,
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
  } = options;

  async function loadHistorySessions() {
    setIsLoadingHistory(true);
    try {
      const response = await listAgentSessions({ limit: 100 });
      if (response.code === 0) {
        setHistorySessions(response.data || []);
        return response.data || [];
      }
      return [];
    } finally {
      setIsLoadingHistory(false);
    }
  }

  async function handleSend(content: string) {
    if (isSidebarMutationPending) {
      return false;
    }

    let ready = transportState === 'connected' && runState === 'idle';

    if (!ready) {
      const nextRuntimeStatus = await refreshState({ force: true, preserveRuntimeOnError: true });
      if (!canConnectGateway(nextRuntimeStatus ?? null)) {
        return false;
      }

      try {
        await connectGateway(activeSessionId || undefined);
        ready = true;
      } catch {
        ready = false;
      }
    }

    if (!ready) {
      return false;
    }

    const id = generateUUIDv4();
    setIsFreshConversation(false);
    setMessages((current) => [
      ...current,
      {
        id,
        kind: 'user',
        text: content,
        createdAt: Date.now()
      }
    ]);

    const task = sendChatMessage(content, {
      id,
      maxSteps: config.maxSteps,
      maxRuntimeMs: config.maxRuntimeMs
    });
    if (task === null) {
      setMessages((current) => current.filter((message) => message.id !== id));
      return false;
    }
    return true;
  }

  async function handleReconnectGateway() {
    if (isSidebarMutationPending) {
      return false;
    }
    if (transportState === 'connected' || transportState === 'connecting') {
      return true;
    }

    const nextRuntimeStatus = await refreshState({ force: true, preserveRuntimeOnError: true });
    if (!canConnectGateway(nextRuntimeStatus ?? null)) {
      setMessages((current) => [
        ...current,
        createErrorMessage({
          code: 'GATEWAY_RECONNECT_BLOCKED',
          message: t('picoclaw.connection.transport.reconnectBlocked', {
            defaultValue: 'ZeroClaw needs device control before reconnecting.'
          }),
          raw: nextRuntimeStatus
        })
      ]);
      return false;
    }

    try {
      await connectGateway(activeSessionId || undefined);
      return true;
    } catch {
      return false;
    }
  }

  async function handleNewConversation() {
    if (isFreshConversation || isSidebarMutationPending) {
      return;
    }

    const closePromise = closeGateway();
    setIsHistoryOpen(false);
    setIsModelConfigOpen(false);
    setMessages([]);
    setTakeover({
      active: false,
      sessionId: undefined,
      reason: 'new_conversation'
    });
    setOverlay(HIDDEN_OVERLAY);
    setTransportState('disconnected');
    setRunState('idle');

    const nextSessionId = agentGateway.rotateSession();
    setActiveSessionId(nextSessionId);
    setIsFreshConversation(true);

    await closePromise;
    const nextRuntimeStatus = await refreshState({ force: true, preserveRuntimeOnError: true });
    if (!canConnectGateway(nextRuntimeStatus ?? null)) {
      return;
    }

    setMessages((current) => [...current, createStatusMessage(t('picoclaw.status.connecting'))]);
    try {
      await connectGateway(nextSessionId);
    } catch {
      // handled by gateway events
    }
  }

  // false when the request could not be sent (the connection is closing):
  // nothing was asked of the server, and the chat says so.
  function handleStop() {
    const sent = sendStopMessage();
    setMessages((current) => [
      ...current,
      createStatusMessage(t(sent ? 'picoclaw.status.stopped' : 'picoclaw.status.stopFailed'))
    ]);
    return sent;
  }

  async function handleOpenHistory() {
    setIsModelConfigOpen(false);
    setIsHistoryOpen(true);
    await loadHistorySessions();
  }

  function handleCloseHistory() {
    setIsHistoryOpen(false);
  }

  async function handleSelectHistorySession(sessionId: string) {
    if (isSwitchingSession || isSidebarMutationPending) {
      return;
    }

    if (sessionId === activeSessionId) {
      setIsHistoryOpen(false);
      return;
    }

    setIsSwitchingSession(true);
    try {
      const response = await getAgentSession(sessionId);
      if (response.code !== 0) {
        const errorMessage =
          (response as { message?: string; msg?: string }).message ||
          (response as { message?: string; msg?: string }).msg ||
          t('picoclaw.history.loadFailed');
        setMessages((current) => [
          ...current,
          createErrorMessage({
            code: 'SESSION_LOAD_FAILED',
            message: errorMessage,
            raw: response
          })
        ]);
        return;
      }

      const loadedMessages = (response.data.messages || []).map(
        (message: { role: 'user' | 'assistant'; content: string }, index: number) => ({
          id: `${response.data.id}-${index}`,
          kind: message.role,
          text: message.content,
          createdAt: Date.now() + index
        })
      );

      const closePromise = closeGateway();
      setMessages(loadedMessages);
      setActiveSessionId(sessionId);
      setIsFreshConversation(false);
      setIsHistoryOpen(false);
      setTakeover({
        active: false,
        sessionId,
        reason: 'history_selected'
      });
      setOverlay(HIDDEN_OVERLAY);
      setTransportState('disconnected');
      setRunState('idle');

      await closePromise;
      const nextRuntimeStatus = await refreshState({ force: true, preserveRuntimeOnError: true });
      setRuntimeStatus((current) =>
        current
          ? {
              ...current,
              current_session: sessionId
            }
          : current
      );

      if (!canConnectGateway(nextRuntimeStatus ?? null)) {
        return;
      }

      try {
        await connectGateway(sessionId);
      } catch {
        // handled by gateway events
      }
    } catch (error) {
      const errorMessage =
        error instanceof Error ? error.message : t('picoclaw.history.loadFailed');
      setMessages((current) => [
        ...current,
        createErrorMessage({
          code: 'SESSION_LOAD_FAILED',
          message: errorMessage,
          raw: error
        })
      ]);
    } finally {
      setIsSwitchingSession(false);
    }
  }

  async function handleDeleteHistorySession(sessionId: string) {
    setIsDeletingSession(true);
    try {
      const response = await deleteAgentSession(sessionId);
      if (response.code === 0) {
        setHistorySessions((current) => current.filter((session) => session.id !== sessionId));
        return;
      }

      const errorMessage =
        (response as { message?: string; msg?: string }).message ||
        (response as { message?: string; msg?: string }).msg ||
        t('picoclaw.history.deleteFailed');
      setMessages((current) => [
        ...current,
        createErrorMessage({
          code: 'SESSION_DELETE_FAILED',
          message: errorMessage,
          raw: response
        })
      ]);
    } catch (error) {
      const errorMessage =
        error instanceof Error ? error.message : t('picoclaw.history.deleteFailed');
      setMessages((current) => [
        ...current,
        createErrorMessage({
          code: 'SESSION_DELETE_FAILED',
          message: errorMessage,
          raw: error
        })
      ]);
    } finally {
      setIsDeletingSession(false);
    }
  }

  return {
    handleSend,
    handleReconnectGateway,
    handleNewConversation,
    handleStop,
    handleOpenHistory,
    loadHistorySessions,
    handleCloseHistory,
    handleSelectHistorySession,
    handleDeleteHistorySession
  };
}
