import { http } from '@/lib/http.ts';

// The AI tools and who may use them (GET and PUT /api/ai/tools): one catalogue
// for the built-in agent and the external MCP clients.
export type AIToolClient = 'agent' | 'mcp';
export type AIToolGroup = 'view' | 'input' | 'power' | 'media' | 'console' | 'device' | 'camera';

export type AITool = {
  name: string;
  group: AIToolGroup;
  // ZeroClaw: allowed, asked for in the chat at each call, or off.
  agent: AIToolAgentChoice;
  agentDefault: AIToolAgentChoice;
  // MCP clients have nobody to ask: allowed or off.
  mcp: 'allow' | 'deny';
  mcpDefault: 'allow' | 'deny';
  // A host control tool: an MCP client gets it only while the MCP service's
  // own host control switch is on.
  host: boolean;
  // This device has what the tool needs now (text recognition installed,
  // the ATX connection, the host's sensors agent set up, ...).
  available: boolean;
};

// damaged: the saved choices could not be read, so every tool is off until
// a reset writes them again.
export type AITools = { tools: AITool[]; damaged?: boolean };

// A choice per tool: "default" forgets it.
export type AIToolAgentChoice = 'allow' | 'ask' | 'deny';
export type AIToolChoice = AIToolAgentChoice | 'default';
// reset forgets every choice of both clients first; it is the only change
// the device takes while the saved choices are damaged.
export type AIToolChanges = Partial<Record<AIToolClient, Record<string, AIToolChoice>>> & {
  reset?: boolean;
};

export function getAITools() {
  return http.get<AITools>('/api/ai/tools');
}

export function setAITools(changes: AIToolChanges) {
  return http.request<AITools>({ method: 'put', url: '/api/ai/tools', data: changes });
}
