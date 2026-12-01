import { useEffect } from 'react';
import { useSetAtom } from 'jotai';

import { agentGateway } from '@/lib/agent-gateway.ts';
import { agentToolQuestionsAtom } from '@/jotai/agent.ts';

// Keeps the open questions of the chat's connection for as long as the chat is
// on screen, whatever it shows (the conversation, the history, the model's
// settings): a question that came meanwhile is still there afterwards. The
// server takes a question away when it is answered, when the run ends or when
// its time runs out.
export function useToolQuestions() {
  const setQuestions = useSetAtom(agentToolQuestionsAtom);

  useEffect(() => {
    const off = [
      agentGateway.on('tool_confirm', ({ id, name, input }) => {
        setQuestions((current) =>
          current.some((item) => item.id === id) ? current : [...current, { id, name, input }]
        );
      }),
      agentGateway.on('tool_confirmed', ({ id }) => {
        setQuestions((current) => current.filter((item) => item.id !== id));
      }),
      // A question does not outlive its run or its connection.
      agentGateway.on('run_state', (state) => {
        if (state === 'idle') setQuestions([]);
      }),
      agentGateway.on('close', () => setQuestions([]))
    ];
    return () => {
      off.forEach((unsubscribe) => unsubscribe());
      setQuestions([]);
    };
  }, [setQuestions]);
}
