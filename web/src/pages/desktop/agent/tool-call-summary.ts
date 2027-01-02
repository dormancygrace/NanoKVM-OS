import type { TFunction } from 'i18next';

import type { GatewayToolCall } from '@/lib/agent-gateway.ts';

const MAX_TYPED_TEXT = 60;

// What the agent is doing with one tool call, in a few words: "Taking a screenshot", "Typing `ls -la`"
// or "Pressing `Ctrl + C`". The tools are the NanoKVM's MCP tools.
export function summarizeToolCall(call: GatewayToolCall, t: TFunction): string {
  // ZeroClaw names an MCP tool <server>__<tool>; the NanoKVM's server is "nanokvm"
  const name = call.name.replace(/^nanokvm__/, '');
  const input = (call.input ?? {}) as Record<string, unknown>;

  switch (name) {
    case 'screenshot':
      return t('picoclaw.tool.screenshot');
    case 'screen_text':
      return t('picoclaw.tool.screenText');
    case 'host_status':
      return t('picoclaw.tool.hostStatus');
    case 'screen_state':
      return t('picoclaw.tool.screenState');
    case 'wait_for_screen':
      return t('picoclaw.tool.waitScreen');
    case 'host_sensors':
      return t('picoclaw.tool.hostSensors');
    case 'computer_log':
      return t('picoclaw.tool.computerLog');
    case 'capture':
      return t('picoclaw.tool.capture', { action: code(String(input.action ?? '')) });
    case 'serial_console': {
      // Never the text: the console may be at a password prompt, and this
      // line is shown in the chat and over the remote screen. The device
      // leaves the text out of the event and says whether the call types at
      // all (text, or a bare Enter) or only reads.
      const sends =
        typeof input.sends === 'boolean' ? input.sends : !!input.text || input.enter === true;
      return t(sends ? 'picoclaw.tool.serialSend' : 'picoclaw.tool.serialRead');
    }
    case 'notify_user':
      return t('picoclaw.tool.notify');
    case 'camera_snapshot':
      return t('picoclaw.tool.cameraSnapshot');
    case 'type_text':
      return typeof input.text === 'string' && input.text
        ? t('picoclaw.tool.type', { text: code(input.text) })
        : t('picoclaw.tool.actions');
    case 'press_keys': {
      const keys = Array.isArray(input.keys)
        ? input.keys.map(String).map(keyLabel).filter(Boolean)
        : [];
      return keys.length > 0
        ? t('picoclaw.tool.hotkey', { keys: code(keys.join(' + ')) })
        : t('picoclaw.tool.actions');
    }
    case 'press_media_key':
    case 'press_system_key':
      return typeof input.key === 'string' && input.key
        ? t('picoclaw.tool.hotkey', { keys: code(input.key) })
        : t('picoclaw.tool.actions');
    case 'click_mouse':
      return t(Number(input.clicks) >= 2 ? 'picoclaw.tool.doubleClick' : 'picoclaw.tool.click');
    case 'move_mouse':
      return t('picoclaw.tool.move');
    case 'drag_mouse':
      return t('picoclaw.tool.drag');
    case 'scroll_mouse':
      return t('picoclaw.tool.scroll');
    case 'power':
      return t('picoclaw.tool.power', { action: code(String(input.action ?? '')) });
    case 'wake_on_lan':
      return t('picoclaw.tool.wake');
    case 'virtual_media':
      return t('picoclaw.tool.media');
    default:
      return t('picoclaw.tool.generic', { name: name || '?' });
  }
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
