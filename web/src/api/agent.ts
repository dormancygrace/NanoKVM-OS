import { http } from '@/lib/http.ts';
import type { AgentRuntimeStatus } from '@/jotai/agent';

type ModelConfigRequest = {
  model: string;
  api_base: string;
  api_key: string;
};

export type AgentSessionListItem = {
  id: string;
  title: string;
  preview: string;
  message_count: number;
  created: string;
  updated: string;
};

export function setAgentModelConfig(data: ModelConfigRequest) {
  return http.post<{ status: AgentRuntimeStatus; key_set?: boolean; installed?: boolean }>(
    '/api/agent/model/config',
    data,
    { sensitive: true }
  );
}

// The model in use, never its key.
export type AgentStoredModel = { model: string; api_base: string; key_set: boolean };

export function getAgentModelConfig() {
  return http.get<AgentStoredModel>('/api/agent/model/config');
}

export function listAgentSessions(params?: { offset?: number; limit?: number }) {
  // http.get already wraps its argument as axios `params`.
  return http.get<AgentSessionListItem[]>('/api/agent/sessions', params);
}

export function getAgentSession(id: string) {
  return http.get<{ id: string; messages: { role: 'user' | 'assistant'; content: string }[] }>(
    `/api/agent/sessions/${encodeURIComponent(id)}`
  );
}

export function deleteAgentSession(id: string) {
  return http.delete(`/api/agent/sessions/${encodeURIComponent(id)}`);
}

export function getRuntimeStatus() {
  return http.get<AgentRuntimeStatus>('/api/agent/runtime/status');
}

export function setAIControlMode(mode: 'off' | 'mcp' | 'agent') {
  return http.request({
    method: 'put',
    url: '/api/ai/control/mode',
    data: { mode }
  });
}

export function installRuntime() {
  return http.post<{ status: AgentRuntimeStatus; installed?: boolean }>(
    '/api/agent/runtime/install'
  );
}

export function uninstallRuntime() {
  return http.post<{ status: AgentRuntimeStatus; installed?: boolean }>(
    '/api/agent/runtime/uninstall'
  );
}
