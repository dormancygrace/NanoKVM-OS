import type { TFunction } from 'i18next';

import type { GatewayToolCall } from '@/lib/agent-gateway.ts';

const MAX_TYPED_TEXT = 60;

type KvmAction = {
  action: string;
  text?: string;
  keys?: string[];
};

// What the agent is doing with one tool call, in a few words: "Taking a screenshot", "Typing `ls -la`"
// or "Pressing `Enter`". A call to the keyboard and mouse can hold several actions.
export function summarizeToolCall(call: GatewayToolCall, t: TFunction): string {
  // ZeroClaw names an MCP tool <server>__<tool>; the NanoKVM's server is "nanokvm"
  const name = call.name.replace(/^nanokvm__/, '');

  switch (name) {
    case 'kvm_screenshot':
      return t('picoclaw.tool.screenshot');
    case 'kvm_screen_text':
      return t('picoclaw.tool.screenText');
    case 'kvm_actions':
      return summarizeActions(call.input, t) || t('picoclaw.tool.actions');
    default:
      return t('picoclaw.tool.generic', { name: name || '?' });
  }
}

function summarizeActions(input: unknown, t: TFunction): string {
  const lines: string[] = [];
  for (const action of readActions(input)) {
    const line = summarizeAction(action, t);
    // a scroll in ten steps is one line
    if (line && lines[lines.length - 1] !== line) {
      lines.push(line);
    }
  }
  return lines.join(' · ');
}

function summarizeAction(action: KvmAction, t: TFunction): string {
  switch (action.action) {
    case 'type':
      return action.text ? t('picoclaw.tool.type', { text: code(action.text) }) : '';
    case 'hotkey': {
      const keys = (action.keys || []).map(keyLabel).filter(Boolean);
      return keys.length > 0 ? t('picoclaw.tool.hotkey', { keys: code(keys.join(' + ')) }) : '';
    }
    case 'click':
      return t('picoclaw.tool.click');
    case 'double-click':
    case 'double_click':
      return t('picoclaw.tool.doubleClick');
    case 'move':
      return t('picoclaw.tool.move');
    case 'drag':
      return t('picoclaw.tool.drag');
    case 'scroll':
      return t('picoclaw.tool.scroll');
    case 'wait':
      return t('picoclaw.tool.wait');
    default:
      return '';
  }
}

function readActions(input: unknown): KvmAction[] {
  const actions = (input as { actions?: unknown } | null)?.actions;
  if (!Array.isArray(actions)) {
    return [];
  }
  return actions.flatMap((item) => {
    const action = item as Record<string, unknown>;
    if (!action || typeof action.action !== 'string') {
      return [];
    }
    return [
      {
        action: action.action,
        text: typeof action.text === 'string' ? action.text : undefined,
        keys: Array.isArray(action.keys) ? action.keys.map(String) : undefined
      }
    ];
  });
}

// Inline code for the markdown of the chat.
function code(text: string): string {
  const flat = text.replace(/\s+/g, ' ').replace(/`/g, "'").trim();
  const shown = flat.length > MAX_TYPED_TEXT ? `${flat.slice(0, MAX_TYPED_TEXT)}…` : flat;
  return `\`${shown}\``;
}

function keyLabel(key: string): string {
  const trimmed = key.trim();
  return trimmed.length > 1 ? trimmed[0].toUpperCase() + trimmed.slice(1) : trimmed.toUpperCase();
}
