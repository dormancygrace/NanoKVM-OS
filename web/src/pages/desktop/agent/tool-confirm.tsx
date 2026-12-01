import { useEffect, useState } from 'react';
import { Button } from 'antd';
import { useAtomValue, useSetAtom } from 'jotai';
import { ShieldQuestionIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';

import { agentGateway, type GatewayToolConfirmDecision } from '@/lib/agent-gateway.ts';
import { agentToolQuestionsAtom } from '@/jotai/agent.ts';

import { summarizeToolCall } from './tool-call-summary.ts';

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

// What the call would be given, in full: the line above it is cut short, and a
// yes must not be given to a command whose end is not shown.
const argumentsOf = (input: unknown): [string, string][] =>
  input && typeof input === 'object' && !Array.isArray(input)
    ? Object.entries(input).map(([key, value]) => [
        key,
        typeof value === 'string' ? value : JSON.stringify(value)
      ])
    : [];

// The questions of tools that ask first (Settings > AI > Tools): the agent
// wants to call such a tool and waits; the user allows it once, allows it for
// the rest of this chat, or refuses.
export const ToolConfirm = () => {
  const { t } = useTranslation();
  const questions = useAtomValue(agentToolQuestionsAtom);
  const setQuestions = useSetAtom(agentToolQuestionsAtom);
  // The ids being answered: their buttons wait for the server to take the question away.
  const [answering, setAnswering] = useState<ReadonlySet<string>>(new Set());

  function answer(id: string, decision: GatewayToolConfirmDecision) {
    setAnswering((current) => new Set(current).add(id));
    if (!agentGateway.answerToolConfirm(id, decision)) {
      setQuestions((current) => current.filter((item) => item.id !== id));
    }
  }

  if (questions.length === 0) return null;

  return (
    <div className="space-y-2 px-3 pt-3">
      {questions.map((question) => (
        <div
          key={question.id}
          role="alertdialog"
          aria-label={t('picoclaw.confirm.title')}
          className="border-tint/[0.12] bg-tint/[0.05] space-y-2 rounded-xl border px-3 py-2.5"
        >
          <div className="flex items-start gap-2">
            <ShieldQuestionIcon className="mt-0.5 shrink-0 text-amber-500" size={16} />
            <div className="min-w-0 space-y-0.5">
              <div className="text-fg text-sm">{t('picoclaw.confirm.title')}</div>
              <div className="text-fg-muted text-xs break-words">
                {summarizeToolCall(question, t).replace(/`/g, '')}
              </div>
            </div>
          </div>
          {argumentsOf(question.input).length > 0 && (
            <dl className="border-tint/[0.08] m-0 max-h-40 space-y-1 overflow-y-auto rounded-lg border px-2.5 py-2 text-xs">
              {argumentsOf(question.input).map(([key, value]) => (
                <div key={key} className="flex gap-2">
                  <dt className="text-fg-muted shrink-0">{key}</dt>
                  <dd className="text-fg m-0 min-w-0 font-mono break-words whitespace-pre-wrap">
                    {value}
                  </dd>
                </div>
              ))}
            </dl>
          )}
          <div className="flex flex-wrap justify-end gap-2">
            <Button
              size="small"
              danger
              disabled={answering.has(question.id)}
              onClick={() => answer(question.id, 'deny')}
            >
              {t('picoclaw.confirm.deny')}
            </Button>
            <Button
              size="small"
              disabled={answering.has(question.id)}
              onClick={() => answer(question.id, 'chat')}
            >
              {t('picoclaw.confirm.chat')}
            </Button>
            <Button
              size="small"
              type="primary"
              disabled={answering.has(question.id)}
              onClick={() => answer(question.id, 'once')}
            >
              {t('picoclaw.confirm.once')}
            </Button>
          </div>
        </div>
      ))}
    </div>
  );
};
