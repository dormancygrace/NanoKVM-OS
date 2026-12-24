const serialSessionKey = 'nanokvm.serial-session';
const serialResumeKey = 'nanokvm.serial-resume';
// The shell this tab is attached to: a reload or a reconnect returns to it.
const shellSessionKey = 'nanokvm.shell-session';

// The terminal alone, in a tab of its own.
const terminalAddress = '/#/terminal?popout=1';

function openTerminalTab(key: string, value: string, address = terminalAddress) {
  const tab = window.open('about:blank', '_blank');
  if (!tab) return;
  try {
    // A new tab starts with a copy of this one's sessionStorage.
    tab.sessionStorage.removeItem(serialSessionKey);
    tab.sessionStorage.removeItem(serialResumeKey);
    tab.sessionStorage.removeItem(shellSessionKey);
    tab.sessionStorage.setItem(key, value);
    tab.opener = null;
    tab.location.replace(address);
  } catch {
    tab.close();
  }
}

export function openSerialTerminal(query: string) {
  openTerminalTab(serialSessionKey, query);
}

// Opens a running shell in a new tab.
export function openShellTerminal(id: string) {
  openTerminalTab(shellSessionKey, id);
}

// Opens a terminal of the computer, through its agent. It ends with the page:
// there is nothing to come back to.
export function openComputerTerminal() {
  openTerminalTab(shellSessionKey, '', '/#/terminal/computer?popout=1');
}

export function readSerialSession(): URLSearchParams {
  return new URLSearchParams(window.sessionStorage.getItem(serialSessionKey) ?? '');
}

// What this tab's terminal is attached to: a serial port, or with '' the
// shell.
export function storeSerialSession(query: string) {
  window.sessionStorage.removeItem(serialResumeKey);
  if (query) window.sessionStorage.setItem(serialSessionKey, query);
  else window.sessionStorage.removeItem(serialSessionKey);
}

export function readShellSession(): string {
  return window.sessionStorage.getItem(shellSessionKey) ?? '';
}

export function storeShellSession(id: string) {
  if (id) window.sessionStorage.setItem(shellSessionKey, id);
  else window.sessionStorage.removeItem(shellSessionKey);
}

export function readSerialResume(): string {
  return window.sessionStorage.getItem(serialResumeKey) ?? '';
}

export function storeSerialResume(id: string) {
  if (id) window.sessionStorage.setItem(serialResumeKey, id);
  else window.sessionStorage.removeItem(serialResumeKey);
}
