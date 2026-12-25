import type { ComputerAgent } from '@/lib/computer-agent.ts';
import { http } from '@/lib/http.ts';
import { getBaseUrl } from '@/lib/service.ts';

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

// since: how long ago the text was copied here, in milliseconds. kept:
// somebody at the computer copied something later, and that stays there.
export function writeComputerClipboard(text: string, since?: number) {
  return http.post<{ kept: boolean }>(
    `${url}/clipboard/write`,
    { text, since },
    { timeout: 20 * 1000, sensitive: true }
  );
}

// What the computer's clipboard holds. A long text and files are read by
// their offer; kind is '' when nothing was copied within the wait.
export type CopiedText = {
  kind: 'text';
  text: string;
  offer: string;
  size: number;
  truncated: boolean;
};
export type CopiedFiles = {
  kind: 'files';
  // The name of the file, or of the archive they come in.
  name: string;
  offer: string;
  // null when they are too many to count.
  size: number | null;
  count: number;
  // The first of them.
  names: string[];
  // asked: the Mac asks its user whether the agent may open them.
  access: '' | 'asked' | 'refused';
};

// wait: for the copy keys, pressed just before, to fill the clipboard.
export function copyFromComputer(wait: number) {
  return http.post<{ kind: '' } | CopiedText | CopiedFiles>(
    `${url}/clipboard/copy`,
    { wait: Math.round(wait) },
    { timeout: 30 * 1000, sensitive: true }
  );
}

export const copiedContentUrl = (offer: string) =>
  `${getBaseUrl('http')}${url}/clipboard/content/${offer}`;
