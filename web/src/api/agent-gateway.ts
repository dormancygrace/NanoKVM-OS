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
  const release = activeSessionId
    ? releaseRuntimeSession(activeSessionId).then(
        () => undefined,
        () => undefined
      )
    : Promise.resolve();
  // Every release that is still on its way stays in the wait. Two closes of
  // one conversation can follow each other quickly (the panel, the page, the
  // panel again), and the earlier release may end last: a chat that reopened
  // after the later one alone would have its session given back under it.
  const earlier = lastClose;
  lastClose = Promise.all([earlier, release]).then(() => undefined);
  return lastClose;
}

// Settled when every close so far has also given its conversation's session
// back to the server: a conversation that is opened again waits for it.
export function gatewayClosed() {
  return lastClose;
}

export { agentGateway };
