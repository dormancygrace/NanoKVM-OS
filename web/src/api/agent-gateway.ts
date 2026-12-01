// Gateway helpers live apart from the REST calls in ./agent.ts so that the
// gateway client is only bundled with the agent sidebar, not the desktop page.
import { agentGateway } from '@/lib/agent-gateway.ts';
import { http } from '@/lib/http.ts';

const sessionIDHeader = 'X-NanoKVM-Agent-Session';

export function connectGateway(sessionId?: string) {
  return agentGateway.connect({ sessionId });
}

function releaseRuntimeSession(sessionId?: string) {
  const activeSessionId = sessionId || agentGateway.getSessionId();
  if (!activeSessionId) {
    return Promise.resolve(null);
  }

  return http.request({
    method: 'delete',
    url: '/api/agent/runtime/session',
    headers: {
      [sessionIDHeader]: activeSessionId
    }
  });
}

export function sendChatMessage(
  content: string,
  options?: { id?: string; maxSteps?: number; maxRuntimeMs?: number; trackState?: boolean }
) {
  return agentGateway.sendChatMessage(content, options);
}

export function sendStopMessage() {
  return agentGateway.sendStopMessage();
}

export async function closeGateway() {
  const activeSessionId = agentGateway.getSessionId();
  agentGateway.close();
  if (!activeSessionId) {
    return;
  }

  await releaseRuntimeSession(activeSessionId).catch(() => undefined);
}

export { agentGateway };
