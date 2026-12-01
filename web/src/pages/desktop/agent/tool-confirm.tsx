import { useEffect, useState } from 'react';
import { Button } from 'antd';
import { ShieldQuestionIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';

import {
  agentGateway,
  type GatewayToolConfirm,
  type GatewayToolConfirmDecision
} from '@/lib/agent-gateway.ts';

import { summarizeToolCall } from './tool-call-summary.ts';

// The questions of tools that ask first (Settings > AI > Tools): the agent
// wants to call such a tool and waits; the user allows it once, allows it for
// the rest of this chat, or refuses. The server takes a question away when it
// is answered, when the run ends or when its time runs out.
export const ToolConfirm = () => {
  const { t } = useTranslation();
  const [questions, setQuestions] = useState<GatewayToolConfirm[]>([]);
  // The ids being answered: their buttons wait for the server to take the question away.
  const [answering, setAnswering] = useState<ReadonlySet<string>>(new Set());

  useEffect(() => {
    const off = [
      agentGateway.on('tool_confirm', (question) => {
        setQuestions((current) =>
          current.some((item) => item.id === question.id) ? current : [...current, question]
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
    return () => off.forEach((unsubscribe) => unsubscribe());
  }, []);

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
