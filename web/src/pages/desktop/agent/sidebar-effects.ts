import { useEffect, useRef } from 'react';
import type { Dispatch, MutableRefObject, SetStateAction } from 'react';
import type { TFunction } from 'i18next';

import { agentGateway, closeGateway, connectGateway, gatewayClosed } from '@/api/agent-gateway.ts';
import {
  clearAgentRuntimeInstallSnapshot,
  setAgentRuntimeInstallSnapshot,
  type AgentRuntimeInstallSnapshot
} from '@/lib/agent-storage.ts';
import { pollWhileVisible } from '@/lib/visible-poll.ts';
import type {
  AgentChatMessage,
  AgentOverlayState,
  AgentRunState,
  AgentRuntimeStatus,
  AgentTakeoverState,
  AgentTransportState
} from '@/jotai/agent.ts';
import { normalizeAIControlStatus, type AIControlStatus } from '@/jotai/ai-control.ts';

import { AGENT_INPUT_KEYBOARD_LOCK_SOURCE, releaseAgentInputFocus } from './keyboard-lock.ts';
import {
  createAssistantMessage,
  createErrorMessage,
  createObservationMessage,
  createStatusMessage,
  createToolCallMessage,
  HIDDEN_OVERLAY,
  retainLatestObservationScreenshot
} from './message-utils.ts';
import { canConnectGateway, isAgentRuntimeInstalling } from './runtime-view.ts';
import type { AgentRefreshOptions } from './sidebar-actions.ts';
import { summarizeToolCall } from './tool-call-summary.ts';

type MessageSetter = Dispatch<SetStateAction<AgentChatMessage[]>>;
type TakeoverSetter = Dispatch<SetStateAction<AgentTakeoverState>>;
type AIControlStatusSetter = Dispatch<SetStateAction<AIControlStatus | null>>;
type KeyboardLockSetter = (action: { source: string; locked: boolean }) => void;

const STATUS_CONFIRM_TIMEOUT_MS = 10_000;
const STATUS_CONFIRM_INTERVAL_MS = 500;
const STATUS_REFRESH_INTERVAL_MS = 3000;

type GatewayEventOptions = {
  t: TFunction;
  refreshStateRef: MutableRefObject<
    (options?: AgentRefreshOptions) => Promise<AgentRuntimeStatus | null>
  >;
  setActiveSessionId: Dispatch<SetStateAction<string>>;
  setTakeover: TakeoverSetter;
  setMessages: MessageSetter;
  setTransportState: Dispatch<SetStateAction<AgentTransportState>>;
  setOverlay: Dispatch<SetStateAction<AgentOverlayState>>;
  setRunState: Dispatch<SetStateAction<AgentRunState>>;
  setRuntimeStatus: Dispatch<SetStateAction<AgentRuntimeStatus | null>>;
  setAIControlStatus: AIControlStatusSetter;
  setKeyboardLock: KeyboardLockSetter;
};

type LifecycleOptions = {
  t: TFunction;
  refreshStateRef: MutableRefObject<
    (options?: AgentRefreshOptions) => Promise<AgentRuntimeStatus | null>
  >;
  setActiveSessionId: Dispatch<SetStateAction<string>>;
  setIsFreshConversation: Dispatch<SetStateAction<boolean>>;
  setMessages: MessageSetter;
  setIsInitializing: Dispatch<SetStateAction<boolean>>;
  // The conversation this opening continues ('' for a new one), and what to
  // do once the opening has taken it.
  carried: string;
  onCarriedTaken?: () => void;
  setTakeover: TakeoverSetter;
  setOverlay: Dispatch<SetStateAction<AgentOverlayState>>;
  setTransportState: Dispatch<SetStateAction<AgentTransportState>>;
  setRunState: Dispatch<SetStateAction<AgentRunState>>;
};

type InstallSnapshotOptions = {
  t: TFunction;
  runtimeStatus: AgentRuntimeStatus | null;
  setInstallSnapshot: Dispatch<SetStateAction<AgentRuntimeInstallSnapshot | null>>;
  previousInstallStateRef: MutableRefObject<{ installing: boolean; status: string }>;
  setMessages: MessageSetter;
};

type GatewayAutoConnectOptions = {
  activeSessionId: string;
  runtimeStatus: AgentRuntimeStatus | null;
  transportState: AgentTransportState;
  disabled?: boolean;
};

export function useAgentGatewayEvents({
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
}: GatewayEventOptions) {
  useEffect(() => {
    let disposed = false;

    function syncAIControlStatus(value: unknown, source: string) {
      const nextControlStatus = normalizeAIControlStatus(value, source);
      if (nextControlStatus) {
        setAIControlStatus(nextControlStatus);
      }
    }

    async function confirmRuntimeStatus(source: string) {
      const deadline = Date.now() + STATUS_CONFIRM_TIMEOUT_MS;
      while (!disposed && Date.now() < deadline) {
        const status = await refreshStateRef.current();
        if (status && status.transitioning !== true) {
          syncAIControlStatus(status, source);
          return status;
        }
        await new Promise((resolve) => window.setTimeout(resolve, STATUS_CONFIRM_INTERVAL_MS));
      }
      return null;
    }

    function clearActiveGatewayUI(reason: string) {
      releaseAgentInputFocus();
      setKeyboardLock({ source: AGENT_INPUT_KEYBOARD_LOCK_SOURCE, locked: false });
      setTakeover((current) => ({
        ...current,
        active: false,
        reason
      }));
      setOverlay(HIDDEN_OVERLAY);
      setTransportState('disconnected');
      setRunState('idle');
    }

    function clearDeviceControlUI(reason: string) {
      releaseAgentInputFocus();
      setKeyboardLock({ source: AGENT_INPUT_KEYBOARD_LOCK_SOURCE, locked: false });
      setTakeover((current) => ({
        ...current,
        active: false,
        reason
      }));
      setOverlay(HIDDEN_OVERLAY);
      setRunState('idle');
    }

    function markRuntimeTransportUnavailable(reason: string) {
      releaseAgentInputFocus();
      setKeyboardLock({ source: AGENT_INPUT_KEYBOARD_LOCK_SOURCE, locked: false });
      setTakeover((current) => ({
        ...current,
        active: false,
        reason
      }));
      setOverlay(HIDDEN_OVERLAY);
      setRunState('idle');
      void refreshStateRef.current({
        force: true,
        preserveRuntimeOnError: true
      });
    }

    const unsubs = [
      agentGateway.on('connected', ({ sessionId }) => {
        setActiveSessionId(sessionId);
        setTakeover({
          active: true,
          sessionId,
          reason: 'connected'
        });
        setMessages((current) => [...current, createStatusMessage(t('picoclaw.status.connected'))]);
      }),
      agentGateway.on('transport_state', (state) => {
        setTransportState(state);

        if (state === 'connected') {
          setActiveSessionId(agentGateway.getSessionId());
          setTakeover((current) => ({
            active: true,
            sessionId: current.sessionId || agentGateway.getSessionId(),
            reason: state
          }));
          return;
        }

        if (state === 'error') {
          markRuntimeTransportUnavailable('transport_error');
          return;
        }

        setTakeover((current) => ({
          ...current,
          active: false,
          reason: state
        }));
        setOverlay(HIDDEN_OVERLAY);
        setRunState('idle');
      }),
      agentGateway.on('run_state', (state) => {
        setRunState(state);
        // what the agent was doing on the screen is no longer true
        if (state === 'idle') {
          setOverlay(HIDDEN_OVERLAY);
        }
      }),
      agentGateway.on('assistant_message', (message) => {
        setMessages((current) => {
          const existingIndex = current.findIndex((item) => item.id === message.id);
          const nextMessage = createAssistantMessage(message);

          if (existingIndex < 0) {
            return [...current, nextMessage];
          }

          const updated = [...current];
          updated[existingIndex] = nextMessage;
          return updated;
        });
      }),
      agentGateway.on('tool_call', (call) => {
        const line = createToolCallMessage(call.id, summarizeToolCall(call, t));
        setMessages((current) =>
          current.some((item) => item.id === line.id) ? current : [...current, line]
        );
        const action = line.text?.split('\n')[0].replace(/`/g, '');
        if (action) {
          setOverlay({
            visible: true,
            message: `${t('picoclaw.overlay.locked')} · ${action}`,
            action
          });
        }
      }),
      // the pointer of a mouse action, over the screen (its line came with the tool call)
      agentGateway.on('tool_action', (action) => {
        setOverlay({
          visible: true,
          message: `${t('picoclaw.overlay.locked')} · ${action.action}`,
          x: action.x,
          y: action.y,
          action: action.action
        });
      }),
      agentGateway.on('observation', (observation) => {
        setMessages((current) =>
          retainLatestObservationScreenshot([...current, createObservationMessage(observation)])
        );
      }),
      agentGateway.on('error', (error) => {
        setMessages((current) => [...current, createErrorMessage(error)]);
      }),
      agentGateway.on('control_mode_changed', (control) => {
        syncAIControlStatus(control, control.source ?? 'gateway');
        setRuntimeStatus((current) =>
          current
            ? {
                ...current,
                control_mode: control.mode,
                transitioning: control.transitioning,
                control,
                capabilities: {
                  chat: current.capabilities?.chat ?? current.ready === true,
                  read_only_tools: current.capabilities?.read_only_tools ?? current.ready === true,
                  device_write: control.can_control
                }
              }
            : current
        );
        if (!control.can_control) {
          if (control.mode === 'mcp') {
            clearActiveGatewayUI('control_mcp');
          } else {
            clearDeviceControlUI('control_released');
          }
        }
      }),
      agentGateway.on('close', (closeEvent) => {
        // The chat was deleted (in another tab): the panel starts empty on a new chat.
        if (closeEvent.code === 4008) {
          clearActiveGatewayUI('chat_deleted');
          setMessages([]);
          setActiveSessionId(agentGateway.getSessionId());
          return;
        }
        if (closeEvent.code === 4006) {
          clearActiveGatewayUI('control_mode_switched');
          setAIControlStatus((current) =>
            current
              ? {
                  ...current,
                  transitioning: true,
                  canControlAgent: false,
                  source: 'gateway_close'
                }
              : current
          );
          setRuntimeStatus((current) =>
            current
              ? {
                  ...current,
                  transitioning: true
                }
              : current
          );
          void confirmRuntimeStatus('gateway_close').then((status) => {
            if (disposed || status?.control_mode !== 'mcp') return;
            setMessages((current) => [
              ...current,
              createStatusMessage(t('picoclaw.status.controlSwitchedToMCP'))
            ]);
          });
          return;
        }
        if (closeEvent.code === 4007) {
          clearActiveGatewayUI('runtime_stopped');
          setAIControlStatus((current) =>
            current
              ? {
                  ...current,
                  mode: current.mode === 'agent' ? 'off' : current.mode,
                  transitioning: false,
                  canControlAgent: false,
                  source: 'gateway_runtime_stopped'
                }
              : current
          );
          setRuntimeStatus((current) =>
            current
              ? {
                  ...current,
                  ready: false,
                  status: 'stopped',
                  current_session: '',
                  control_mode: current.control_mode === 'agent' ? 'off' : current.control_mode,
                  transitioning: false,
                  control: current.control
                    ? {
                        ...current.control,
                        mode: current.control.mode === 'agent' ? 'off' : current.control.mode,
                        transitioning: false,
                        can_control: false
                      }
                    : current.control,
                  capabilities: {
                    chat: false,
                    read_only_tools: false,
                    device_write: false
                  }
                }
              : current
          );
          void confirmRuntimeStatus('gateway_runtime_stopped');
          setMessages((current) => [
            ...current,
            createStatusMessage(t('picoclaw.status.runtimeStopped'))
          ]);
          return;
        }
        if (closeEvent.code === 1000) {
          setMessages((current) => [
            ...current,
            createStatusMessage(t('picoclaw.status.disconnected'))
          ]);
        }
      })
    ];

    return () => {
      disposed = true;
      unsubs.forEach((unsubscribe) => unsubscribe());
    };
  }, [
    setActiveSessionId,
    setMessages,
    setOverlay,
    setRunState,
    setRuntimeStatus,
    setAIControlStatus,
    setKeyboardLock,
    setTakeover,
    setTransportState,
    t,
    refreshStateRef
  ]);
}

export function useAgentSidebarLifecycle({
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
}: LifecycleOptions) {
  const tRef = useRef(t);
  const takenRef = useRef(onCarriedTaken);
  takenRef.current = onCarriedTaken;
  // (what the chat was opened with: it does not change while the chat is open)
  const carriedRef = useRef(carried);

  useEffect(() => {
    tRef.current = t;
  }, [t]);

  useEffect(() => {
    let cancelled = false;

    async function openSidebar() {
      // A conversation carried over from the panel or the page goes on with
      // its messages as they are; otherwise the chat opens on a new one. The
      // id is set before anything is awaited: nothing may connect without it.
      const carried = carriedRef.current;
      const nextSessionId = carried || agentGateway.rotateSession();
      setActiveSessionId(nextSessionId);
      setIsFreshConversation(!carried);
      if (!carried) setMessages([]);
      try {
        if (carried) {
          // (the old connection has given the session back by then)
          await gatewayClosed();
          if (cancelled) return;
        }
        const nextRuntimeStatus = await refreshStateRef.current();
        if (cancelled) {
          return;
        }

        if (nextRuntimeStatus?.installing) {
          setMessages((current) => [
            ...current,
            createStatusMessage(tRef.current('picoclaw.install.installing'))
          ]);
          return;
        }

        if (nextRuntimeStatus?.installed === false) {
          setMessages((current) => [
            ...current,
            createStatusMessage(tRef.current('picoclaw.install.requiredDescription'))
          ]);
          return;
        }

        if (nextRuntimeStatus?.model_configured === false) {
          setMessages((current) => [
            ...current,
            createStatusMessage(tRef.current('picoclaw.model.requiredDescription'))
          ]);
          return;
        }

        if (!canConnectGateway(nextRuntimeStatus ?? null)) {
          return;
        }

        setMessages((current) => [
          ...current,
          createStatusMessage(tRef.current('picoclaw.status.connecting'))
        ]);
        try {
          await connectGateway(nextSessionId);
        } catch {
          // handled by gateway events
        }
      } finally {
        if (!cancelled) {
          // Taken up or not (the runtime may not be ready): this opening has
          // it now, as the conversation it shows.
          if (carried) takenRef.current?.();
          setIsInitializing(false);
        }
      }
    }

    void openSidebar();

    return () => {
      cancelled = true;
      void closeGateway();
      setTakeover((current) => ({
        ...current,
        active: false,
        reason: 'panel_closed'
      }));
      setOverlay(HIDDEN_OVERLAY);
      setTransportState('disconnected');
      setRunState('idle');
    };
  }, [
    refreshStateRef,
    setActiveSessionId,
    setIsFreshConversation,
    setIsInitializing,
    setMessages,
    setOverlay,
    setRunState,
    setTakeover,
    setTransportState
  ]);
}

export function useAgentInstallRefresh(
  isRuntimeInstallActive: boolean,
  refreshStateRef: MutableRefObject<
    (options?: AgentRefreshOptions) => Promise<AgentRuntimeStatus | null>
  >
) {
  useEffect(() => {
    if (!isRuntimeInstallActive) {
      return;
    }

    const stopPolling = pollWhileVisible(() => {
      void refreshStateRef.current();
    }, 1000);

    return () => {
      stopPolling();
    };
  }, [isRuntimeInstallActive, refreshStateRef]);
}

export function useAgentGatewayAutoConnect({
  activeSessionId,
  runtimeStatus,
  transportState,
  disabled
}: GatewayAutoConnectOptions) {
  const lastAttemptAtRef = useRef(0);

  useEffect(() => {
    // Never without the conversation's id: the gateway would make one up, and
    // the page would then show one conversation and talk in another.
    if (
      disabled ||
      !activeSessionId ||
      !canConnectGateway(runtimeStatus) ||
      transportState === 'connected' ||
      transportState === 'connecting'
    ) {
      return;
    }

    const now = Date.now();
    if (now - lastAttemptAtRef.current < STATUS_REFRESH_INTERVAL_MS) {
      return;
    }

    lastAttemptAtRef.current = now;
    void connectGateway(activeSessionId).catch(() => undefined);
  }, [activeSessionId, runtimeStatus, transportState, disabled]);
}

export function useAgentStatusRefresh(
  disabled: boolean,
  refreshStateRef: MutableRefObject<
    (options?: AgentRefreshOptions) => Promise<AgentRuntimeStatus | null>
  >
) {
  useEffect(() => {
    if (disabled) {
      return;
    }

    const stopPolling = pollWhileVisible(() => {
      void refreshStateRef.current();
    }, STATUS_REFRESH_INTERVAL_MS);

    return () => {
      stopPolling();
    };
  }, [disabled, refreshStateRef]);
}

export function useAgentInstallSnapshotSync({
  t,
  runtimeStatus,
  setInstallSnapshot,
  previousInstallStateRef,
  setMessages
}: InstallSnapshotOptions) {
  useEffect(() => {
    if (!runtimeStatus) {
      return;
    }

    const isInstalling = isAgentRuntimeInstalling(runtimeStatus);

    if (isInstalling) {
      const nextSnapshot = {
        installing: true,
        installProgress: runtimeStatus.install_progress,
        installStage: runtimeStatus.install_stage,
        status: runtimeStatus.status
      };
      setInstallSnapshot(nextSnapshot);
      setAgentRuntimeInstallSnapshot(nextSnapshot);
    } else {
      setInstallSnapshot(null);
      clearAgentRuntimeInstallSnapshot();
    }

    const previous = previousInstallStateRef.current;
    if (previous.installing && !isInstalling) {
      if (runtimeStatus.installed === true) {
        setMessages((current) => [...current, createStatusMessage(t('picoclaw.install.success'))]);
      } else {
        setMessages((current) => [
          ...current,
          createErrorMessage({
            code: (runtimeStatus.status || 'runtime_install_failed').toUpperCase(),
            message: runtimeStatus.last_error || t('picoclaw.install.failed'),
            raw: runtimeStatus
          })
        ]);
      }
    }

    previousInstallStateRef.current = {
      installing: isInstalling,
      status: runtimeStatus.status
    };
  }, [runtimeStatus, setInstallSnapshot, setMessages, t, previousInstallStateRef]);
}
