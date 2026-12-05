import { LayoutDashboardIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';
import { Link } from 'react-router-dom';

import { MenuTooltip } from '@/components/menu-tooltip.tsx';

// Open the overview regardless of the configured start page.
export const OverviewLink = () => {
  const { t } = useTranslation();
  const label = t('overview.title');
  return (
    <MenuTooltip title={label}>
      <Link
        to="/overview"
        aria-label={label}
        data-toolbar-control
        className="hover:text-fg-strong flex h-[30px] w-[30px] items-center justify-center rounded text-neutral-300 hover:bg-neutral-700/80"
      >
        <LayoutDashboardIcon size={18} />
      </Link>
    </MenuTooltip>
  );
};
