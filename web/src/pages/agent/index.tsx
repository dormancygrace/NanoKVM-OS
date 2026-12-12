import { useSetAtom } from 'jotai';
import { useTranslation } from 'react-i18next';
import { useNavigate } from 'react-router-dom';

import { agentChatOpenAtom } from '@/jotai/agent.ts';
import { Head } from '@/components/head.tsx';
import { Sidebar } from '@/pages/desktop/agent';

// The assistant on a page of its own: the chat without the remote screen
// beside it, so no video stream is opened. What the agent sees arrives in the
// chat as its screenshots. Among the other pages the navigation is its way
// out; in a window of its own (alone) closing the window is.
export const AgentPage = ({ alone }: { alone: boolean }) => {
  const { t } = useTranslation();
  const navigate = useNavigate();
  const setChatOpen = useSetAtom(agentChatOpenAtom);

  return (
    <div className="bg-page text-fg flex h-full w-full justify-center">
      <Head title={t('picoclaw.title')} />
      <div data-agent-page="true" className="border-line h-full w-full max-w-4xl sm:border-x">
        <Sidebar
          page
          onClose={alone ? () => navigate('/overview') : undefined}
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
