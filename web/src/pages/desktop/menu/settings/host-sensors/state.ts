import { useEffect, useState } from 'react';

import type { HostReport } from '@/lib/host-sensors.ts';
import { http } from '@/lib/http';
import { pollWhileVisible } from '@/lib/visible-poll.ts';

export type HostSensorsMode = 'off' | 'agent' | 'serial' | 'network';
export type WatchdogAction = 'off' | 'notify' | 'reset' | 'cycle';
type HostSensorsState = {
  mode: HostSensorsMode;
  serial: { port: string; state: string };
  network: { interface: string; addresses: string[]; path: string };
  // The setups of NanoKVM OS Agent, for a download instead of the helper disk.
  agent: { path: string; available: boolean; size: number };
  linuxAgent?: { path: string; available: boolean; size: number };
  macosAgent?: { path: string; available: boolean; size: number };
  // The host watchdog: what to do after how long a silence of the agent;
  // armed once a report came; last is its last decision (a message key).
  watchdog?: { action: WatchdogAction; minutes: number; armed: boolean; last: string };
  // The agent version the package brings; '' when unknown.
  agentVersion: string;
  status: {
    report: HostReport | null;
    transport: string;
    age: number;
    stale: boolean;
  };
  // Which readings are shown: the exceptions to the default (lib/host-sensors),
  // and the readings of the overview's card (none: the overview's own choice).
  view: { overrides: Record<string, boolean>; pinned?: string[] };
  // The helper disk with the agent's setup, as the computer sees it.
  disk: { attached: boolean; stale: boolean; wanted: boolean };
};

const url = '/api/vm/host-sensors';

// The state of the sensors, with how it is changed. The settings page of
// NanoKVM OS Agent reads it once for all of its sections.
export const useHostSensorsSettings = () => {
  const [state, setState] = useState<HostSensorsState>();
  const [saving, setSaving] = useState(false);
  const [failed, setFailed] = useState(false);
  // The last poll got no answer: the readings kept on the page are old.
  const [lost, setLost] = useState(false);
  useEffect(() => {
    let disposed = false;
    const poll = async () => {
      try {
        const rsp = await http.request<HostSensorsState>({ method: 'get', url, timeout: 8000 });
        if (disposed) return;
        if (rsp.code === 0) setState(rsp.data);
        setLost(rsp.code !== 0);
      } catch {
        // The last state stays on the page, marked as not fresh: its age
        // and freshness are the server's and no longer advance.
        if (!disposed) setLost(true);
      }
    };
    void poll();
    const stop = pollWhileVisible(() => void poll(), 3000);
    return () => {
      disposed = true;
      stop();
    };
  }, []);

  const save = async (path: string, data: unknown) => {
    setSaving(true);
    setFailed(false);
    try {
      const rsp = await http.request<HostSensorsState>({ method: 'put', url: url + path, data });
      if (rsp.code !== 0) throw new Error(rsp.msg);
      setState(rsp.data);
      return true;
    } catch {
      setFailed(true);
      return false;
    } finally {
      setSaving(false);
    }
  };

  return { state, saving, failed, lost, save };
};
export type HostSensorsSettings = ReturnType<typeof useHostSensorsSettings>;
