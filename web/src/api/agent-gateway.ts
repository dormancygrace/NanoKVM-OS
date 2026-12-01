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

let lastClose: Promise<void> = Promise.resolve();

export function closeGateway() {
  const activeSessionId = agentGateway.getSessionId();
  agentGateway.close();
  lastClose = activeSessionId
    ? releaseRuntimeSession(activeSessionId).then(
        () => undefined,
        () => undefined
      )
    : Promise.resolve();
  return lastClose;
}

// Settled when the last close has also given the conversation's session back
// to the server: a conversation that is opened again waits for it.
export function gatewayClosed() {
  return lastClose;
}

// A conversation that moves with the user between the chat's panel and its
// page. Whoever leads away names it; the chat that opens next continues it
// instead of starting a new one, and forgets it once it has tried to connect.
let carried = '';

export function carryConversation() {
  carried = agentGateway.getSessionId();
}

export function carriedConversation() {
  return carried;
}

export function forgetCarriedConversation() {
  carried = '';
}

export { agentGateway };
