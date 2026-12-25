import { useCallback } from 'react';
import { message } from 'antd';
import { useTranslation } from 'react-i18next';

import { useComputerAgent } from './useComputerAgent.ts';

// The errors the server names (agent.cpp, clipboard_problem), and those of
// this browser's own (hooks/useComputerClipboard.ts).
const problems = ['empty', 'denied', 'failed', 'unavailable', 'toolong', 'busy'];

// Says what went wrong with the shared clipboard. An empty one is no error.
export function useClipboardProblem() {
  const { t } = useTranslation();
  const { exchange } = useComputerAgent();
  return useCallback(
    (problem: string) => {
      const known = problems.includes(problem) ? problem : 'failed';
      const text = t(`computer.clipboardErrors.${known}`, {
        limit: t(exchange ? 'computer.limitLong' : 'computer.limitShort')
      });
      if (known === 'empty') message.info(text);
      else message.error(text);
    },
    [exchange, t]
  );
}
