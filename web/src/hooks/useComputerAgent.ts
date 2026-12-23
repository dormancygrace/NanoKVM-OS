import { useEffect, useState } from 'react';

import { noComputerAgent, sameComputerAgent } from '@/lib/computer-agent.ts';
import { subscribeLiveStatus } from '@/lib/live-status.ts';

// What the program on the computer can do now, from the live status every
// page polls anyway. A request that failed keeps the last answer.
export function useComputerAgent() {
  const [agent, setAgent] = useState(noComputerAgent);
  useEffect(
    () =>
      subscribeLiveStatus((status) => {
        if (!status) return;
        const next = status.agent ?? noComputerAgent;
        setAgent((last) => (sameComputerAgent(last, next) ? last : next));
      }),
    []
  );
  return agent;
}
