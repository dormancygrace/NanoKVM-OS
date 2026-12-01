import { atom } from 'jotai';

import { getAgentMaxRuntimeMs, getAgentMaxSteps } from '@/lib/agent-storage.ts';

export type AgentTransportState = 'disconnected' | 'connecting' | 'connected' | 'error';

export type AgentRunState = 'idle' | 'busy';

export type AgentRuntimeStatus = {
  ready: boolean;
  installed: boolean;
  installing: boolean;
  install_progress?: number;
  install_stage?: string;
  model_configured: boolean;
  model_name?: string;
  status: string;
  last_error?: string;
  checked_at?: string;
  current_session?: string;
  control_mode: 'off' | 'mcp' | 'agent';
  transitioning?: boolean;
  control?: {
    mode: 'off' | 'mcp' | 'agent';
    transitioning: boolean;
    can_control: boolean;
    last_error?: string;
    changed_at?: string;
  };
  capabilities?: {
    chat: boolean;
    read_only_tools: boolean;
    device_write: boolean;
  };
};

export type AgentMessageKind =
  'user' | 'assistant' | 'status' | 'tool_action' | 'observation' | 'error';

export type AgentChatMessage = {
  id: string;
  kind: AgentMessageKind;
  text?: string;
  imageBase64?: string;
  createdAt: number;
  action?: string;
  pending?: boolean;
  raw?: unknown;
};

export type AgentOverlayState = {
  visible: boolean;
  message: string;
  x?: number;
  y?: number;
  action?: string;
};

export type AgentTakeoverState = {
  active: boolean;
  sessionId?: string;
  reason?: string;
};

export type AgentConfigState = {
  maxSteps: number;
  maxRuntimeMs: number;
};

// A tool call that waits for the user's yes or no (Settings > AI > Tools: Ask).
export type AgentToolQuestion = {
  id: string;
  name: string;
  input?: unknown;
};

export const agentChatOpenAtom = atom(false);
// The open questions of the chat's connection. Kept apart from the card that
// shows them: the card is not on screen in every view of the chat.
export const agentToolQuestionsAtom = atom<AgentToolQuestion[]>([]);
export const agentMessagesAtom = atom<AgentChatMessage[]>([]);
export const agentTransportStateAtom = atom<AgentTransportState>('disconnected');
export const agentRunStateAtom = atom<AgentRunState>('idle');
export const agentRuntimeStatusAtom = atom<AgentRuntimeStatus | null>(null);
export const agentOverlayAtom = atom<AgentOverlayState>({
  visible: false,
  message: ''
});
export const agentConfigAtom = atom<AgentConfigState>({
  maxSteps: getAgentMaxSteps(),
  maxRuntimeMs: getAgentMaxRuntimeMs()
});
export const agentTakeoverStateAtom = atom<AgentTakeoverState>({
  active: false
});
