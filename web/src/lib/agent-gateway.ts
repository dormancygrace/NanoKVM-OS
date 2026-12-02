import { clearAgentSessionId, setAgentSessionId } from '@/lib/agent-storage.ts';
import { getBaseUrl } from '@/lib/service.ts';

type GatewayTransportState = 'disconnected' | 'connecting' | 'connected' | 'error';

type GatewayRunState = 'idle' | 'busy';

type GatewayControlStatus = {
  mode: 'off' | 'mcp' | 'agent';
  transitioning: boolean;
  can_control: boolean;
  last_error?: string;
  changed_at?: string;
  source?: string;
};

export type GatewayAssistantMessage = {
  id: string;
  text: string;
  raw: Record<string, unknown>;
};

export type GatewayToolAction = {
  id: string;
  action: string;
  x?: number;
  y?: number;
  raw: Record<string, unknown>;
};

// A tool the agent calls: its name (<server>__<tool> for MCP tools) and arguments.
export type GatewayToolCall = {
  id: string;
  name: string;
  input: unknown;
};

// A tool that asks first: the agent wants to call it and waits for the user's answer.
export type GatewayToolConfirm = GatewayToolCall & {
  timeoutMs: number;
};

// How a question ended: the user's answer, or the run ended or the time ran out.
export type GatewayToolConfirmDecision = 'once' | 'chat' | 'deny';

export type GatewayObservation = {
  id: string;
  text?: string;
  // the screenshot, as an address of the page's own (URL.createObjectURL)
  imageUrl?: string;
  raw: Record<string, unknown>;
};

export type GatewayError = {
  code: string;
  message: string;
  raw?: unknown;
};

type GatewayClose = {
  code: number;
  reason: string;
};

type GatewayEventMap = {
  connected: { sessionId: string };
  transport_state: GatewayTransportState;
  run_state: GatewayRunState;
  assistant_message: GatewayAssistantMessage;
  tool_action: GatewayToolAction;
  tool_call: GatewayToolCall;
  tool_confirm: GatewayToolConfirm;
  tool_confirmed: { id: string; decision: string };
  observation: GatewayObservation;
  error: GatewayError;
  close: GatewayClose;
  control_mode_changed: GatewayControlStatus;
};

type EventName = keyof GatewayEventMap;
type Listener<T extends EventName> = (payload: GatewayEventMap[T]) => void;

type ConnectOptions = {
  sessionId?: string;
  autoReconnect?: boolean;
};

type SendMessageOptions = {
  id?: string;
  maxSteps?: number;
  maxRuntimeMs?: number;
  trackState?: boolean;
};

const CLOSE_ERRORS: Record<number, string> = {
  4001: 'AI_LOCK_HELD',
  4002: 'RUNTIME_UNAVAILABLE',
  4003: 'AUTH_FAILED',
  4004: 'AI_TAKEN_OVER',
  4005: 'UPSTREAM_CLOSED',
  4006: 'AI_MODE_CONFLICT',
  4007: 'RUNTIME_STOPPED',
  4008: 'SESSION_DELETED'
};

export function generateUUIDv4() {
  if (typeof crypto !== 'undefined' && typeof crypto.randomUUID === 'function') {
    return crypto.randomUUID();
  }

  // randomUUID needs a secure context; getRandomValues also works over plain HTTP.
  const bytes = crypto.getRandomValues(new Uint8Array(16));
  bytes[6] = (bytes[6] & 0x0f) | 0x40;
  bytes[8] = (bytes[8] & 0x3f) | 0x80;
  const hex = Array.from(bytes, (byte) => byte.toString(16).padStart(2, '0')).join('');
  return `${hex.slice(0, 8)}-${hex.slice(8, 12)}-${hex.slice(12, 16)}-${hex.slice(16, 20)}-${hex.slice(20)}`;
}

class AgentGateway {
  private ws: WebSocket | null = null;
  private listeners = new Map<EventName, Set<Listener<EventName>>>();
  private connectPromise: Promise<string> | null = null;
  private sessionId = '';
  private connectionAttemptId = 0;
  private autoReconnect = false;
  private reconnectAttempts = 0;
  private reconnectTimer: ReturnType<typeof setTimeout> | null = null;
  private explicitClose = false;
  // A screenshot arrives as two messages: one that says it follows, then its
  // bytes as the next binary message (nothing else is sent as binary).
  private pendingPicture: {
    id: string;
    text: string;
    mime: string;
    raw: Record<string, unknown>;
  } | null = null;
  // The address of the last screenshot: the chat keeps only the latest one.
  private pictureUrl = '';

  public connect(options: ConnectOptions = {}) {
    if (options.sessionId) {
      this.sessionId = options.sessionId;
      setAgentSessionId(options.sessionId);
    } else if (!this.ws || this.ws.readyState === WebSocket.CLOSED) {
      this.sessionId = generateUUIDv4();
      setAgentSessionId(this.sessionId);
    }

    if (
      this.ws &&
      (this.ws.readyState === WebSocket.OPEN || this.ws.readyState === WebSocket.CONNECTING)
    ) {
      return this.connectPromise ?? Promise.resolve(this.sessionId);
    }

    this.autoReconnect = !!options.autoReconnect;
    this.explicitClose = false;
    this.clearReconnectTimer();
    this.setTransportState('connecting');

    const sessionId = this.sessionId || generateUUIDv4();
    const attemptId = ++this.connectionAttemptId;
    this.sessionId = sessionId;
    setAgentSessionId(sessionId);
    // binary=1: this page reads a screenshot as a binary message. A server
    // from before that form ignores it and sends base64, which is read too.
    const url = `${getBaseUrl('ws')}/api/agent/ws?session_id=${encodeURIComponent(sessionId)}&binary=1`;

    this.connectPromise = new Promise<string>((resolve, reject) => {
      const ws = new WebSocket(url);
      ws.binaryType = 'arraybuffer';
      this.pendingPicture = null;
      this.ws = ws;

      ws.onopen = () => {
        if (this.ws !== ws || this.connectionAttemptId !== attemptId) {
          return;
        }
        this.reconnectAttempts = 0;
        this.emit('connected', { sessionId });
        this.setTransportState('connected');
        this.setRunState('idle');
        resolve(sessionId);
      };

      ws.onerror = () => {
        if (this.ws !== ws || this.connectionAttemptId !== attemptId) {
          return;
        }
        this.setTransportState('error');
      };

      ws.onclose = (event) => {
        if (this.ws !== ws || this.connectionAttemptId !== attemptId) {
          return;
        }
        this.ws = null;
        // The chat was deleted (here or in another tab): a new chat, no reconnect to the old one.
        if (event.code === 4008) {
          this.autoReconnect = false;
          clearAgentSessionId();
          this.sessionId = generateUUIDv4();
          setAgentSessionId(this.sessionId);
        }

        if (
          event.code !== 1000 &&
          event.code !== 4006 &&
          event.code !== 4007 &&
          event.code !== 4008
        ) {
          const code = CLOSE_ERRORS[event.code] || 'UNKNOWN';
          if (code !== 'UNKNOWN') {
            this.emit('error', {
              code,
              message: event.reason || code
            });
          }
        }

        this.emit('close', {
          code: event.code,
          reason: event.reason
        });

        this.setTransportState(
          event.code === 1000 || event.code === 4006 || event.code === 4007 || event.code === 4008
            ? 'disconnected'
            : 'error'
        );
        this.setRunState('idle');

        if (!this.explicitClose) {
          reject(new Error(event.reason || 'gateway closed'));
          if (this.autoReconnect && event.code !== 4006 && event.code !== 4007) {
            this.scheduleReconnect();
          }
        }
      };

      ws.onmessage = (event) => {
        if (this.ws !== ws || this.connectionAttemptId !== attemptId) {
          return;
        }
        this.handleMessage(event.data);
      };
    }).finally(() => {
      if (this.connectionAttemptId === attemptId) {
        this.connectPromise = null;
      }
    });

    return this.connectPromise;
  }

  public on<T extends EventName>(eventName: T, listener: Listener<T>) {
    const current = this.listeners.get(eventName) || new Set();
    current.add(listener as Listener<EventName>);
    this.listeners.set(eventName, current);

    return () => {
      current.delete(listener as Listener<EventName>);
      if (current.size === 0) {
        this.listeners.delete(eventName);
      }
    };
  }

  public sendChatMessage(content: string, options: SendMessageOptions = {}) {
    const trimmed = content.trim();
    if (!trimmed || !this.ws || this.ws.readyState !== WebSocket.OPEN) {
      return null;
    }

    const id = options.id || generateUUIDv4();
    if (options.trackState !== false) {
      this.setRunState('busy');
    }

    this.ws.send(
      JSON.stringify({
        id,
        session_id: this.sessionId,
        type: 'message.send',
        payload: {
          content: trimmed,
          max_steps: options.maxSteps,
          max_runtime_ms: options.maxRuntimeMs
        }
      })
    );

    return { id, sessionId: this.sessionId };
  }

  // The user's answer to a tool.confirm: once, for the rest of this chat, or no.
  public answerToolConfirm(id: string, decision: GatewayToolConfirmDecision) {
    if (!this.ws || this.ws.readyState !== WebSocket.OPEN) {
      return false;
    }

    this.ws.send(
      JSON.stringify({
        type: 'tool.answer',
        session_id: this.sessionId,
        payload: { id, decision }
      })
    );
    return true;
  }

  public sendStopMessage() {
    if (!this.ws || this.ws.readyState !== WebSocket.OPEN) {
      return false;
    }

    this.ws.send(
      JSON.stringify({
        type: 'message.cancel',
        session_id: this.sessionId,
        payload: {}
      })
    );
    return true;
  }

  public close(code = 1000, reason = 'NORMAL_CLOSURE') {
    this.explicitClose = true;
    this.clearReconnectTimer();

    if (this.ws && this.ws.readyState === WebSocket.OPEN) {
      this.ws.close(code, reason);
    } else if (this.ws && this.ws.readyState === WebSocket.CONNECTING) {
      this.ws.close();
    }

    this.ws = null;
    this.setTransportState('disconnected');
    this.setRunState('idle');
  }

  public rotateSession() {
    this.close();
    clearAgentSessionId();
    this.sessionId = generateUUIDv4();
    setAgentSessionId(this.sessionId);
    return this.sessionId;
  }

  public getSessionId() {
    return this.sessionId;
  }

  private scheduleReconnect() {
    this.clearReconnectTimer();
    this.reconnectAttempts += 1;
    const delay = Math.min(1000 * this.reconnectAttempts, 5000);
    this.reconnectTimer = setTimeout(() => {
      this.connect({ sessionId: this.sessionId, autoReconnect: true }).catch(() => undefined);
    }, delay);
  }

  private clearReconnectTimer() {
    if (this.reconnectTimer) {
      clearTimeout(this.reconnectTimer);
      this.reconnectTimer = null;
    }
  }

  private setTransportState(state: GatewayTransportState) {
    this.emit('transport_state', state);
  }

  private setRunState(state: GatewayRunState) {
    this.emit('run_state', state);
  }

  // The bytes of the screenshot that was just announced, shown from an address
  // of the page's own: no base64 on the way and none in the page's memory.
  private handlePicture(data: ArrayBuffer | Blob) {
    const pending = this.pendingPicture;
    this.pendingPicture = null;
    if (!pending) {
      return;
    }
    if (this.pictureUrl) {
      URL.revokeObjectURL(this.pictureUrl);
    }
    this.pictureUrl = URL.createObjectURL(new Blob([data], { type: pending.mime }));
    this.emit('observation', {
      id: pending.id,
      text: pending.text,
      imageUrl: this.pictureUrl,
      raw: pending.raw
    });
  }

  private handleMessage(rawData: string | ArrayBuffer | Blob) {
    if (typeof rawData !== 'string') {
      this.handlePicture(rawData);
      return;
    }

    let message: Record<string, unknown>;
    try {
      message = JSON.parse(rawData) as Record<string, unknown>;
    } catch {
      this.emit('error', {
        code: 'INVALID_MESSAGE',
        message: 'Failed to parse gateway message',
        raw: rawData
      });
      return;
    }

    const type = String(message.type || '');
    if (type === 'typing.start') {
      this.setRunState('busy');
      return;
    }
    // a run (one prompt) ends here, after its text, tool calls and errors
    if (type === 'typing.stop') {
      this.setRunState('idle');
      return;
    }
    if (type === 'pong') {
      return;
    }
    if (type === 'error') {
      this.emit('error', {
        code: String(message.code || 'ERROR'),
        message: String(message.message || 'Gateway error'),
        raw: message
      });
      return;
    }
    if (type === 'control.mode_changed') {
      const payload = (message.payload || {}) as Record<string, unknown>;
      const mode = String(payload.mode || 'off');
      if (mode === 'off' || mode === 'mcp' || mode === 'agent') {
        this.emit('control_mode_changed', {
          mode,
          transitioning: payload.transitioning === true,
          can_control: payload.can_control === true,
          last_error: typeof payload.last_error === 'string' ? payload.last_error : undefined,
          changed_at: typeof payload.changed_at === 'string' ? payload.changed_at : undefined,
          source: typeof payload.source === 'string' ? payload.source : undefined
        });
      }
      return;
    }
    if (type === 'tool.call') {
      const payload = (message.payload || {}) as Record<string, unknown>;
      this.emit('tool_call', {
        id: String(message.id || generateUUIDv4()),
        name: typeof payload.name === 'string' ? payload.name : '',
        input: payload.input
      });
      return;
    }
    if (type === 'tool.confirm') {
      const payload = (message.payload || {}) as Record<string, unknown>;
      this.emit('tool_confirm', {
        id: String(payload.id || message.id || ''),
        name: typeof payload.name === 'string' ? payload.name : '',
        input: payload.input,
        timeoutMs: typeof payload.timeout_ms === 'number' ? payload.timeout_ms : 120000
      });
      return;
    }
    if (type === 'tool.confirmed') {
      const payload = (message.payload || {}) as Record<string, unknown>;
      this.emit('tool_confirmed', {
        id: String(payload.id || message.id || ''),
        decision: typeof payload.decision === 'string' ? payload.decision : ''
      });
      return;
    }
    if (type === 'message.create' || type === 'message.update') {
      this.emit('assistant_message', {
        id: String(message.id || generateUUIDv4()),
        text: extractText(message),
        raw: message
      });
      return;
    }

    if (type === 'observation') {
      const payload = (message.payload || {}) as Record<string, unknown>;
      const image = payload.image as { mime_type?: unknown } | undefined;
      if (image && typeof image === 'object') {
        this.pendingPicture = {
          id: String(message.id || generateUUIDv4()),
          text: extractText(message),
          mime: typeof image.mime_type === 'string' ? image.mime_type : 'image/jpeg',
          raw: message
        };
        return;
      }
      // A server from before the binary form (this page can be open next to
      // one): the picture as base64 in the message.
      const legacy = payload.image_base64;
      if (typeof legacy === 'string' && legacy) {
        try {
          const bytes = Uint8Array.from(atob(legacy), (c) => c.charCodeAt(0));
          this.pendingPicture = {
            id: String(message.id || generateUUIDv4()),
            text: extractText(message),
            mime: typeof payload.mime_type === 'string' ? payload.mime_type : 'image/jpeg',
            raw: message
          };
          this.handlePicture(bytes.buffer);
        } catch {
          // not base64: no picture to show
        }
        return;
      }
    }

    const action = extractAction(message);
    if (action) {
      this.emit('tool_action', {
        id: String(message.id || generateUUIDv4()),
        action: action.action,
        x: action.x,
        y: action.y,
        raw: message
      });
      return;
    }
  }

  private emit<T extends EventName>(eventName: T, payload: GatewayEventMap[T]) {
    const current = this.listeners.get(eventName);
    if (!current) {
      return;
    }

    current.forEach((listener) => {
      (listener as Listener<T>)(payload);
    });
  }
}

function extractText(message: Record<string, unknown>) {
  const payload = (message.payload || {}) as Record<string, unknown>;
  const content = payload.content ?? message.content ?? payload.text ?? message.text;

  if (typeof content === 'string') {
    return normalizeLiteralEmptyText(content);
  }
  if (Array.isArray(content)) {
    return content
      .map((item) => {
        if (typeof item === 'string') {
          return normalizeLiteralEmptyText(item);
        }
        if (item && typeof item === 'object' && 'text' in item) {
          return normalizeLiteralEmptyText(String((item as Record<string, unknown>).text || ''));
        }
        return '';
      })
      .filter(Boolean)
      .join('\n')
      .trim();
  }

  return '';
}

function extractAction(message: Record<string, unknown>) {
  const payload = (message.payload || {}) as Record<string, unknown>;
  const actionValue = payload.action || message.action || payload.tool_name || message.tool_name;

  if (typeof actionValue !== 'string') {
    return null;
  }

  const action = normalizeLiteralEmptyText(actionValue);
  if (!action) {
    return null;
  }

  const x = typeof payload.x === 'number' ? payload.x : undefined;
  const y = typeof payload.y === 'number' ? payload.y : undefined;

  return {
    action,
    x,
    y
  };
}

function normalizeLiteralEmptyText(value: string) {
  const trimmed = value.trim();
  if (!trimmed) {
    return '';
  }

  const normalized = trimmed.toLowerCase();
  if (normalized === 'null' || normalized === 'undefined') {
    return '';
  }

  return trimmed;
}

export const agentGateway = new AgentGateway();
