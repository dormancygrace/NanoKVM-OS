import { Divider } from 'antd';
import { ChevronRightIcon, GripVerticalIcon } from 'lucide-react';

interface ExpandProps {
  toggleMenu: (expanded: boolean) => void;
}

export const Expand = ({ toggleMenu }: ExpandProps) => {
  return (
    <div className="flex items-center rounded-lg bg-neutral-800/50 p-1">
      <strong>
        <div className="text-fg-muted flex size-[26px] cursor-move items-center justify-center select-none">
          <GripVerticalIcon size={18} />
        </div>
      </strong>

      <Divider type="vertical" style={{ margin: '0 4px' }} />

      <div
        data-toolbar-control
        className="hover:text-fg-strong text-fg-muted rounded-control flex size-[26px] cursor-pointer items-center justify-center hover:bg-neutral-800/60"
        onClick={() => toggleMenu(true)}
      >
        <ChevronRightIcon size={18} />
      </div>
    </div>
  );
};
