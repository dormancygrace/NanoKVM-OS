import { http } from '@/lib/http.ts';

export type MCPConfig = {
  enabled: boolean;
  apiKey: string;
  controlMode: 'off' | 'mcp' | 'agent';
  transitioning: boolean;
  // The power, virtual_media and wake_on_lan tools are offered.
  allowHostControl?: boolean;
  allowPlainHttp?: boolean;
  httpPort?: number;
};

export function getMCPConfig() {
  return http.get<MCPConfig>('/api/mcp/config');
}

export function setMCPEnabled(enabled: boolean) {
  return http.post<MCPConfig>('/api/mcp/config', { enabled });
}

export function setMCPHostControl(enabled: boolean) {
  return http.post<MCPConfig>('/api/mcp/host-control', { enabled });
}

export function setMCPPlainHttp(enabled: boolean) {
  return http.post<MCPConfig>('/api/mcp/plain-http', { enabled });
}

export function regenerateMCPAPIKey() {
  return http.post<MCPConfig>('/api/mcp/key/regenerate');
}
