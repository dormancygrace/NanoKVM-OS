import type { ComputerAgent } from '@/lib/computer-agent.ts';
import { http } from '@/lib/http.ts';

const url = '/api/vm/computer-agent';

export type ComputerAgentSettings = { clipboard: boolean; files: boolean; terminal: boolean };
export type ComputerAgentState = {
  // The USB composition has the agent's interface.
  usb: boolean;
  // A program answered over USB and waits for this NanoKVM to be approved.
  approval: boolean;
  fingerprint: string;
  version: string;
  // It is NanoKVM OS Agent, not another program that speaks its protocol.
  ours: boolean;
  // The agent can remove itself from the computer, and how far that is.
  // unconfirmed: the connection ended after it started.
  removable: boolean;
  removal: '' | 'asked' | 'started' | 'declined' | 'failed' | 'unconfirmed';
  settings: ComputerAgentSettings;
  status: ComputerAgent;
};

export function getComputerAgent() {
  return http.get<ComputerAgentState>(url);
}

export function setComputerAgent(settings: Partial<ComputerAgentSettings>) {
  return http.request<ComputerAgentState>({ method: 'put', url, data: settings });
}

export function removeComputerAgent() {
  return http.post<ComputerAgentState>(`${url}/remove`);
}

// What is copied is often a password: neither text goes to the console.
export function readComputerClipboard() {
  return http.post<{ text: string; truncated: boolean }>(
    `${url}/clipboard/read`,
    {},
    { timeout: 20 * 1000, sensitive: true }
  );
}

export function writeComputerClipboard(text: string) {
  return http.post(`${url}/clipboard/write`, { text }, { timeout: 20 * 1000, sensitive: true });
}
