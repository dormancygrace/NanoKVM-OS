import { useSetAtom } from 'jotai';
import { useTranslation } from 'react-i18next';

import { agentChatOpenAtom } from '@/jotai/agent.ts';
import { Robot } from '@/components/icons/robot.tsx';
import { MenuTooltip } from '@/components/menu-tooltip.tsx';
import { useDismissMobileMenu } from '@/components/mobile-menu-context.ts';
import { MenuIconButton } from '@/components/ui/menu.tsx';

type AgentProps = {
  tooltipPlacement?: 'top' | 'bottom' | 'left' | 'right';
};

export const Agent = ({ tooltipPlacement = 'bottom' }: AgentProps) => {
  const { t } = useTranslation();
  const setIsChatOpen = useSetAtom(agentChatOpenAtom);
  const dismissMobileMenu = useDismissMobileMenu();

  return (
    <MenuTooltip title={t('picoclaw.title')} placement={tooltipPlacement}>
      <MenuIconButton
        label={t('picoclaw.title')}
        onClick={() => {
          dismissMobileMenu();
          setIsChatOpen((open) => !open);
        }}
      >
        <Robot size={18} />
      </MenuIconButton>
    </MenuTooltip>
  );
};
