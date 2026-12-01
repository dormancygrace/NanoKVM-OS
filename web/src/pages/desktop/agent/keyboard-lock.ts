export const AGENT_INPUT_KEYBOARD_LOCK_SOURCE = 'agent-input';
export const AGENT_MODEL_CONFIG_KEYBOARD_LOCK_SOURCE = 'agent-model-config';

export function releaseAgentInputFocus() {
  if (typeof document === 'undefined') {
    return;
  }

  const activeElement = document.activeElement;
  if (!(activeElement instanceof HTMLElement)) {
    return;
  }

  if (activeElement.closest('[data-agent-sidebar="true"]')) {
    activeElement.blur();
  }
}
