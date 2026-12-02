// A conversation that moves with the user between the chat's panel and its
// page travels in the state of that one navigation: the chat that opens where
// the navigation arrives continues it, and a navigation that ends anywhere
// else carries it nowhere. Nothing is kept beside the navigation, so there is
// nothing to expire while a page is still loading and nothing left over for a
// chat opened later.
export type Handoff = { agentConversation: string };

export const handoffState = (sessionId: string): Handoff => ({ agentConversation: sessionId });

export const handoffOf = (state: unknown) =>
  typeof state === 'object' &&
  state !== null &&
  'agentConversation' in state &&
  typeof state.agentConversation === 'string'
    ? state.agentConversation
    : '';
