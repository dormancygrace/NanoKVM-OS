import { http } from '@/lib/http.ts';

// The AI tools and who may use them (GET and PUT /api/ai/tools): one catalogue
// for the built-in agent and the external MCP clients.
export type AIToolClient = 'agent' | 'mcp';
export type AIToolGroup = 'view' | 'input' | 'power' | 'media';

export type AITool = {
  name: string;
  group: AIToolGroup;
  agent: boolean;
  agentDefault: boolean;
  mcp: boolean;
  mcpDefault: boolean;
};

// damaged: the saved choices could not be read, so every tool is off until
// a change writes them again.
export type AITools = { tools: AITool[]; damaged?: boolean };

// A choice per tool: "default" forgets it.
export type AIToolChoice = 'allow' | 'deny' | 'default';
export type AIToolChanges = Partial<Record<AIToolClient, Record<string, AIToolChoice>>>;

export function getAITools() {
  return http.get<AITools>('/api/ai/tools');
}

export function setAITools(changes: AIToolChanges) {
  return http.request<AITools>({ method: 'put', url: '/api/ai/tools', data: changes });
}
