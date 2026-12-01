const AGENT_SESSION_ID_KEY = 'nano-kvm-agent-session-id';
const AGENT_MAX_STEPS_KEY = 'nano-kvm-agent-max-steps';
const AGENT_MAX_RUNTIME_KEY = 'nano-kvm-agent-max-runtime-ms';
const AGENT_RUNTIME_INSTALL_SNAPSHOT_KEY = 'nano-kvm-agent-runtime-install-snapshot';

export type AgentRuntimeInstallSnapshot = {
  installing: boolean;
  installProgress?: number;
  installStage?: string;
  status?: string;
};

function getSessionStore() {
  try {
    return window.sessionStorage;
  } catch {
    return null;
  }
}

export function setAgentSessionId(sessionId: string) {
  const sessionStore = getSessionStore();
  sessionStore?.setItem(AGENT_SESSION_ID_KEY, sessionId);
  localStorage.setItem(AGENT_SESSION_ID_KEY, sessionId);
}

export function clearAgentSessionId() {
  const sessionStore = getSessionStore();
  sessionStore?.removeItem(AGENT_SESSION_ID_KEY);
  localStorage.removeItem(AGENT_SESSION_ID_KEY);
}

export function getAgentMaxSteps() {
  const value = localStorage.getItem(AGENT_MAX_STEPS_KEY);
  const parsed = value ? Number(value) : 20;
  return Math.max(1, Math.min(50, Number.isFinite(parsed) ? parsed : 20));
}

export function getAgentMaxRuntimeMs() {
  const value = localStorage.getItem(AGENT_MAX_RUNTIME_KEY);
  const parsed = value ? Number(value) : 120000;
  if (!Number.isFinite(parsed) || parsed <= 0) {
    return 120000;
  }
  return parsed;
}

export function getAgentRuntimeInstallSnapshot(): AgentRuntimeInstallSnapshot | null {
  const value = localStorage.getItem(AGENT_RUNTIME_INSTALL_SNAPSHOT_KEY);
  if (!value) {
    return null;
  }

  try {
    const parsed = JSON.parse(value) as AgentRuntimeInstallSnapshot;
    if (!parsed || typeof parsed !== 'object') {
      return null;
    }
    return {
      installing: parsed.installing === true,
      installProgress:
        typeof parsed.installProgress === 'number' ? parsed.installProgress : undefined,
      installStage: typeof parsed.installStage === 'string' ? parsed.installStage : undefined,
      status: typeof parsed.status === 'string' ? parsed.status : undefined
    };
  } catch {
    return null;
  }
}

export function setAgentRuntimeInstallSnapshot(snapshot: AgentRuntimeInstallSnapshot) {
  localStorage.setItem(AGENT_RUNTIME_INSTALL_SNAPSHOT_KEY, JSON.stringify(snapshot));
}

export function clearAgentRuntimeInstallSnapshot() {
  localStorage.removeItem(AGENT_RUNTIME_INSTALL_SNAPSHOT_KEY);
}
