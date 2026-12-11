import { ComponentProps, MouseEvent, ReactNode } from 'react';
import clsx from 'clsx';
import { CheckIcon } from 'lucide-react';

import { releasePointerMenuFocus } from '@/lib/menu-focus.ts';

// Building blocks for the menus of the remote console's bar. The heading of
// a menu = MenuTitle; an action or a submenu = MenuRow; one of several
// options = MenuOption; a button of the bar itself = MenuIconButton. All are
// real buttons: reachable with Tab, activated with Enter and Space. A
// pointer click gives the focus back (lib/menu-focus.ts). Colours come from
// the semantic tokens (assets/styles/index.css).

type MenuTitleProps = {
  // Controls beside the title (for example an upload button).
  actions?: ReactNode;
  className?: string;
  children: ReactNode;
};

export const MenuTitle = ({ actions, className, children }: MenuTitleProps) => (
  <div className={clsx('flex flex-wrap items-center justify-between gap-2 px-1', className)}>
    <span className="text-fg text-base font-bold">{children}</span>
    {actions}
  </div>
);

type ButtonProps = Omit<ComponentProps<'button'>, 'type'>;

// The remaining props (including the ref and the event handlers a wrapping
// Popover, Popconfirm or MenuSubmenu injects) go to the button.
function pointerRelease(onClick: ButtonProps['onClick']) {
  return (event: MouseEvent<HTMLButtonElement>) => {
    releasePointerMenuFocus(event);
    onClick?.(event);
  };
}

const menuRowClass =
  'nanokvm-button-base text-fg hover:bg-tint/10 flex min-h-[30px] w-full cursor-pointer items-center gap-2 rounded-control px-3 py-1 select-none disabled:cursor-not-allowed disabled:opacity-40 disabled:hover:bg-transparent';

type MenuRowProps = ButtonProps & {
  icon?: ReactNode;
  // The current value, at the end of the row.
  detail?: ReactNode;
};

export const MenuRow = ({ icon, detail, className, onClick, children, ...props }: MenuRowProps) => (
  <button
    type="button"
    className={clsx(menuRowClass, detail != null && 'flex-wrap gap-y-0.5', className)}
    onClick={pointerRelease(onClick)}
    {...props}
  >
    {icon}
    {children != null && <span className="min-w-0">{children}</span>}
    {detail != null && (
      <span className="text-fg-muted ml-auto max-w-full pl-4 text-right wrap-break-word">
        {detail}
      </span>
    )}
  </button>
);

type MenuOptionProps = ButtonProps & {
  checked: boolean;
  // Drawn between the check mark and the label.
  icon?: ReactNode;
};

// One of several options: the chosen one has a check mark before it. The
// options are buttons reached with Tab, not items of an ARIA menu, so the
// choice is told with aria-pressed.
export const MenuOption = ({
  checked,
  icon,
  className,
  onClick,
  children,
  ...props
}: MenuOptionProps) => (
  <button
    type="button"
    aria-pressed={checked}
    className={clsx(menuRowClass, 'pr-5 pl-2', className)}
    onClick={pointerRelease(onClick)}
    {...props}
  >
    <span className="text-accent flex size-4 shrink-0 items-center justify-center">
      {checked && <CheckIcon strokeWidth={3} size={16} aria-hidden />}
    </span>
    {icon}
    <span className="min-w-0">{children}</span>
  </button>
);

// The look of a button of the bar. MenuItem draws its trigger with it too.
export const menuIconButtonClass =
  'text-fg hover:text-fg-strong hover:bg-tint/15 flex size-[30px] shrink-0 cursor-pointer items-center justify-center rounded-control select-none';

type MenuIconButtonProps = ButtonProps & {
  // Accessible name; the tooltip around the button shows the same text.
  label: string;
};

export const MenuIconButton = ({
  label,
  className,
  onClick,
  children,
  ...props
}: MenuIconButtonProps) => (
  <button
    type="button"
    aria-label={label}
    data-toolbar-control
    className={clsx('nanokvm-button-base', menuIconButtonClass, className)}
    onClick={pointerRelease(onClick)}
    {...props}
  >
    {children}
  </button>
);
