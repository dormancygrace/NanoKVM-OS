import { useSetAtom } from 'jotai';
import { useTranslation } from 'react-i18next';
import { useNavigate } from 'react-router-dom';

import { agentChatOpenAtom } from '@/jotai/agent.ts';
import { Head } from '@/components/head.tsx';
import { Sidebar } from '@/pages/desktop/agent';

// The assistant on a page of its own: the chat without the remote screen
// beside it, so no video stream is opened. What the agent sees arrives in the
// chat as its screenshots.
export const AgentPage = () => {
  const { t } = useTranslation();
  const navigate = useNavigate();
  const setChatOpen = useSetAtom(agentChatOpenAtom);

  return (
    <div className="bg-page text-fg fixed inset-0 flex justify-center">
      <Head title={t('picoclaw.title')} />
      <div data-agent-page="true" className="border-line h-full w-full max-w-4xl sm:border-x">
        <Sidebar
          onClose={() => navigate('/overview')}
          onOpenScreen={(carry) => {
            // the chat stays open beside the screen, on the same conversation
            setChatOpen(true);
            navigate('/screen', { state: carry });
          }}
        />
      </div>
    </div>
  );
};
