import {
  cloneElement,
  useCallback,
  useContext,
  useEffect,
  useId,
  useMemo,
  useRef,
  useState,
  type HTMLAttributes,
  type ReactElement,
  type FocusEvent as ReactFocusEvent,
  type KeyboardEvent as ReactKeyboardEvent,
  type MouseEvent as ReactMouseEvent,
  type ReactNode,
  type Ref
} from 'react';
import { Popover, type PopoverProps } from 'antd';
import clsx from 'clsx';
import { useAtomValue, useSetAtom } from 'jotai';
import { ChevronLeftIcon, XIcon } from 'lucide-react';
import { createPortal } from 'react-dom';
import { useTranslation } from 'react-i18next';

import { releasePointerMenuFocus } from '@/lib/menu-focus.ts';
import { menuCloseSignalAtom, submenuOpenCountAtom } from '@/jotai/settings.ts';
import { useMediaQuery } from '@/hooks/useMediaQuery.ts';
import { menuIconButtonClass } from '@/components/ui/menu.tsx';

import { MenuTooltip } from './menu-tooltip.tsx';
import {
  MobileMenuItemContext,
  MobileMenuNavigationContext,
  type MobileMenuItemContextValue,
  type MobileMenuNavigationContextValue,
  type MobileMenuNavigationEntry
} from './mobile-menu-context.ts';

const desktopMenuPopoverZIndex = 999;

export const MobileMenuItemProvider = ({
  children,
  mobilePlacement,
  mobilePopoverClassName,
  dismissMenuKey,
  onRequestMobileMenuDismiss
}: MobileMenuItemContextValue & { children: ReactNode }) => (
  <MobileMenuItemContext.Provider
    value={{ mobilePlacement, mobilePopoverClassName, dismissMenuKey, onRequestMobileMenuDismiss }}
  >
    {children}
  </MobileMenuItemContext.Provider>
);

const MobileMenuPanel = ({
  content,
  open,
  onClose
}: {
  content: ReactNode;
  open: boolean;
  onClose: () => void;
}) => {
  const { t } = useTranslation();
  const [activePath, setActivePath] = useState<MobileMenuNavigationEntry[]>([]);
  const activePathRef = useRef<MobileMenuNavigationEntry[]>([]);
  const [layerHost, setLayerHost] = useState<HTMLDivElement | null>(null);
  const reset = useCallback((notify = false) => {
    if (notify) [...activePathRef.current].reverse().forEach((entry) => entry.onDismiss?.());
    activePathRef.current = [];
    setActivePath([]);
  }, []);
  useEffect(() => {
    if (!open) reset(true);
  }, [open, reset]);
  const push = useCallback((entry: MobileMenuNavigationEntry) => {
    const current = activePathRef.current;
    const index = current.findIndex((item) => item.id === entry.id);
    const next = index === -1 ? [...current, entry] : current.slice(0, index + 1);
    current
      .slice(index === -1 ? current.length : index + 1)
      .reverse()
      .forEach((item) => item.onDismiss?.());
    activePathRef.current = next;
    setActivePath(next);
  }, []);
  const pop = useCallback(() => {
    const active = activePathRef.current[activePathRef.current.length - 1];
    if (!active || active.canLeave?.() === false) return;
    active.onDismiss?.();
    const next = activePathRef.current.slice(0, -1);
    activePathRef.current = next;
    setActivePath(next);
  }, []);
  const close = useCallback(() => {
    if (activePathRef.current[activePathRef.current.length - 1]?.canLeave?.() === false) return;
    reset(true);
    onClose();
  }, [onClose, reset]);
  useEffect(() => {
    if (!open) return;
    const onKeyDown = (event: KeyboardEvent) => {
      if (event.key === 'Escape') {
        event.preventDefault();
        close();
      }
    };
    window.addEventListener('keydown', onKeyDown, true);
    return () => window.removeEventListener('keydown', onKeyDown, true);
  }, [close, open]);
  const navigation = useMemo<MobileMenuNavigationContextValue>(
    () => ({ activePath, layerHost, push, pop, close }),
    [activePath, close, layerHost, pop, push]
  );
  const activeEntry = activePath[activePath.length - 1];
  return (
    <MobileMenuNavigationContext.Provider value={navigation}>
      <div className="nanokvm-mobile-menu-panel">
        {activeEntry && (
          <div className="flex h-8 min-w-0 items-center border-b border-neutral-700/80 px-1">
            <button
              type="button"
              className="nanokvm-button-base hover:text-fg-strong flex size-[30px] shrink-0 items-center justify-center rounded text-neutral-300 hover:bg-neutral-700/80"
              onClick={pop}
              aria-label={t('settings.back')}
            >
              <ChevronLeftIcon size={18} />
            </button>
            <span className="min-w-0 flex-1 truncate px-2 text-sm text-neutral-100">
              {activeEntry.title}
            </span>
            <button
              type="button"
              className="nanokvm-button-base hover:text-fg-strong flex size-[30px] shrink-0 items-center justify-center rounded text-neutral-300 hover:bg-neutral-700/80"
              onClick={close}
              aria-label={t('settings.close')}
            >
              <XIcon size={17} />
            </button>
          </div>
        )}
        <div className="nanokvm-mobile-menu-panel__body">
          <div
            className={clsx(
              'nanokvm-mobile-menu-panel__root',
              activeEntry && 'pointer-events-none invisible'
            )}
            aria-hidden={activeEntry ? true : undefined}
          >
            {content}
          </div>
          <div ref={setLayerHost} className="contents" />
        </div>
      </div>
    </MobileMenuNavigationContext.Provider>
  );
};

// What the keyboard can reach inside a submenu.
const FOCUSABLE =
  'button:not(:disabled), a[href], input:not(:disabled), select:not(:disabled), textarea:not(:disabled), [tabindex]:not([tabindex="-1"])';

// A submenu beside its row on a desktop. The pointer opens it by hovering
// (or as popoverProps says). The keyboard opens it with Enter, Space or the
// right arrow on the row and lands on its first control; Tab moves between
// the controls; Escape or the left arrow closes it and returns to the row.
const DesktopSubmenu = ({
  content,
  children,
  popoverProps,
  onBeforeLeave
}: Pick<MenuSubmenuProps, 'content' | 'children' | 'popoverProps' | 'onBeforeLeave'>) => {
  const [keyboardOpen, setKeyboardOpen] = useState(false);
  const triggerRef = useRef<HTMLElement | null>(null);
  const contentRef = useRef<HTMLDivElement | null>(null);
  const controlled = popoverProps?.open !== undefined;
  const onOpenChange = popoverProps?.onOpenChange;

  // The submenu's layer is drawn a moment after it opens.
  useEffect(() => {
    if (!keyboardOpen) return;
    let frame = 0;
    let tries = 0;
    const focusFirst = () => {
      const first = contentRef.current?.querySelector<HTMLElement>(FOCUSABLE);
      if (first) first.focus();
      else if (++tries < 30) frame = requestAnimationFrame(focusFirst);
    };
    frame = requestAnimationFrame(focusFirst);
    return () => cancelAnimationFrame(frame);
  }, [keyboardOpen]);

  const close = (returnFocus: boolean) => {
    if (onBeforeLeave?.() === false) return;
    setKeyboardOpen(false);
    onOpenChange?.(false);
    if (returnFocus) triggerRef.current?.focus();
  };
  // Opened from the keyboard, it stays until the focus leaves it and its row.
  const closeWhenFocusLeaves = (event: ReactFocusEvent<HTMLElement>) => {
    if (!keyboardOpen) return;
    const next = event.relatedTarget;
    if (next instanceof Node) {
      if (contentRef.current?.contains(next) || triggerRef.current?.contains(next)) return;
    }
    close(false);
  };

  const trigger = cloneElement(children as ReactElement<TriggerProps>, {
    ref: triggerRef,
    'aria-haspopup': 'dialog',
    'aria-expanded': controlled ? popoverProps?.open : keyboardOpen,
    onKeyDown: (event: ReactKeyboardEvent<HTMLElement>) => {
      children.props.onKeyDown?.(event);
      if (event.defaultPrevented) return;
      if (event.key === 'Enter' || event.key === ' ' || event.key === 'ArrowRight') {
        event.preventDefault();
        setKeyboardOpen(true);
        onOpenChange?.(true);
      }
    },
    onBlur: (event: ReactFocusEvent<HTMLElement>) => {
      children.props.onBlur?.(event);
      closeWhenFocusLeaves(event);
    }
  });

  return (
    <Popover
      content={
        <div
          ref={contentRef}
          onBlur={closeWhenFocusLeaves}
          onKeyDown={(event) => {
            // The left arrow closes the submenu unless a control inside uses
            // it itself: a text field, or a slider that has just moved.
            const typing =
              event.target instanceof HTMLInputElement ||
              event.target instanceof HTMLTextAreaElement;
            const leftArrow = event.key === 'ArrowLeft' && !typing && !event.defaultPrevented;
            if (event.key === 'Escape' || leftArrow) {
              event.preventDefault();
              event.stopPropagation();
              close(true);
            }
          }}
        >
          {content}
        </div>
      }
      {...popoverProps}
      open={controlled ? popoverProps?.open : keyboardOpen ? true : undefined}
      onOpenChange={(next) => {
        if (!next) setKeyboardOpen(false);
        onOpenChange?.(next);
      }}
    >
      {trigger}
    </Popover>
  );
};

type TriggerProps = HTMLAttributes<HTMLElement> & { ref?: Ref<HTMLElement> };

type MenuSubmenuProps = {
  title: string;
  content: ReactNode;
  children: ReactElement<HTMLAttributes<HTMLElement>>;
  popoverProps?: Omit<PopoverProps, 'children' | 'content'>;
  onBeforeLeave?: () => boolean;
};
export const MenuSubmenu = ({
  title,
  content,
  children,
  popoverProps,
  onBeforeLeave
}: MenuSubmenuProps) => {
  const navigation = useContext(MobileMenuNavigationContext);
  const id = useId();
  const openRef = useRef(popoverProps?.onOpenChange);
  const leaveRef = useRef(onBeforeLeave);
  useEffect(() => {
    openRef.current = popoverProps?.onOpenChange;
  }, [popoverProps?.onOpenChange]);
  useEffect(() => {
    leaveRef.current = onBeforeLeave;
  }, [onBeforeLeave]);
  const dismiss = useCallback(() => openRef.current?.(false), []);
  const openSubmenu = useCallback(() => {
    openRef.current?.(true);
    navigation?.push({
      id,
      title,
      canLeave: () => leaveRef.current?.() !== false,
      onDismiss: dismiss
    });
  }, [dismiss, id, navigation, title]);
  if (!navigation)
    return (
      <DesktopSubmenu content={content} popoverProps={popoverProps} onBeforeLeave={onBeforeLeave}>
        {children}
      </DesktopSubmenu>
    );
  const active = navigation.activePath[navigation.activePath.length - 1]?.id === id;
  const inPath = navigation.activePath.some((entry) => entry.id === id);
  const trigger = cloneElement(children, {
    role: children.props.role ?? 'button',
    tabIndex: children.props.tabIndex ?? 0,
    'aria-haspopup': 'dialog',
    'aria-expanded': active,
    onClick: (event: ReactMouseEvent<HTMLElement>) => {
      children.props.onClick?.(event);
      if (!event.defaultPrevented) openSubmenu();
    },
    onKeyDown: (event: ReactKeyboardEvent<HTMLElement>) => {
      children.props.onKeyDown?.(event);
      if (!event.defaultPrevented && (event.key === 'Enter' || event.key === ' ')) {
        event.preventDefault();
        openSubmenu();
      }
    }
  });
  return (
    <>
      {trigger}
      {inPath && navigation.layerHost
        ? createPortal(
            <div
              className={clsx(
                'nanokvm-mobile-menu-panel__layer',
                !active && 'pointer-events-none invisible'
              )}
              aria-hidden={!active}
            >
              {content}
            </div>,
            navigation.layerHost
          )
        : null}
    </>
  );
};

type MenuItemProps = {
  title: string;
  icon: ReactNode;
  content: ReactNode;
  className?: string;
  disabled?: boolean;
  fresh?: boolean;
  mobilePlacement?: 'left' | 'right' | 'bottom';
  mobilePopoverClassName?: string;
  onOpenChange?: (open: boolean) => void;
  onIntent?: () => void;
  // Outside a toolbar: the title is shown beside the icon, and className
  // gives the trigger its size and shape.
  label?: boolean;
  labelDetail?: string;
  // where the popover opens, when not below the trigger
  placement?: PopoverProps['placement'];
};
export const MenuItem = ({
  title,
  icon,
  content,
  className,
  disabled = false,
  fresh,
  mobilePlacement,
  mobilePopoverClassName,
  onOpenChange,
  onIntent,
  label = false,
  labelDetail,
  placement: fixedPlacement
}: MenuItemProps) => {
  const isBigScreen = useMediaQuery('(min-width: 640px)');
  const setCount = useSetAtom(submenuOpenCountAtom);
  const context = useContext(MobileMenuItemContext);
  const placement = mobilePlacement ?? context.mobilePlacement;
  const overlay = mobilePopoverClassName ?? context.mobilePopoverClassName;
  const [isOpen, setIsOpen] = useState(false);
  const [isTooltipOpen, setIsTooltipOpen] = useState(false);
  const previousDismiss = useRef(context.dismissMenuKey);
  const isOpenRef = useRef(false);
  const onOpenChangeRef = useRef(onOpenChange);
  onOpenChangeRef.current = onOpenChange;
  const menuCloseSignal = useAtomValue(menuCloseSignalAtom);

  const close = useCallback(() => {
    if (!isOpenRef.current) return;
    isOpenRef.current = false;
    setIsTooltipOpen(false);
    setIsOpen(false);
    setCount((count) => Math.max(0, count - 1));
    onOpenChangeRef.current?.(false);
  }, [setCount]);
  const previousCloseSignal = useRef(menuCloseSignal);
  useEffect(() => {
    if (previousCloseSignal.current !== menuCloseSignal) {
      previousCloseSignal.current = menuCloseSignal;
      close();
    }
  }, [close, menuCloseSignal]);
  useEffect(() => {
    if (disabled) close();
  }, [close, disabled]);
  useEffect(() => {
    if (context.dismissMenuKey !== previousDismiss.current) {
      previousDismiss.current = context.dismissMenuKey;
      close();
    }
  }, [close, context.dismissMenuKey]);

  useEffect(
    () => () => {
      if (!isOpenRef.current) return;
      isOpenRef.current = false;
      setCount((count) => Math.max(0, count - 1));
      onOpenChangeRef.current?.(false);
    },
    [setCount]
  );

  const toggle = (next: boolean) => {
    if (next === isOpenRef.current) return;
    isOpenRef.current = next;
    setIsTooltipOpen(false);
    setIsOpen(next);
    setCount((count) => (next ? count + 1 : Math.max(0, count - 1)));
    onOpenChangeRef.current?.(next);
  };
  const popoverPlacement = fixedPlacement
    ? fixedPlacement
    : placement
      ? placement === 'bottom'
        ? 'top'
        : placement === 'right'
          ? 'leftTop'
          : 'rightTop'
      : isBigScreen
        ? 'bottomLeft'
        : 'bottom';
  const tooltipPlacement = placement
    ? placement === 'bottom'
      ? 'top'
      : placement === 'right'
        ? 'left'
        : 'right'
    : 'bottom';
  const triggerNode = (
    <MenuTooltip
      title={title}
      placement={tooltipPlacement}
      overlayClassName={overlay}
      blocked={isOpen || label}
      open={disabled ? undefined : !label && !isOpen && isTooltipOpen}
      onOpenChange={disabled ? undefined : (next) => setIsTooltipOpen(next && !isOpenRef.current)}
    >
      <div
        role="button"
        aria-label={title}
        aria-description={label ? labelDetail : undefined}
        onClick={releasePointerMenuFocus}
        onPointerEnter={disabled ? undefined : onIntent}
        onFocus={disabled ? undefined : onIntent}
        tabIndex={disabled ? -1 : 0}
        onKeyDown={(event) => {
          if (!disabled && (event.key === 'Enter' || event.key === ' ')) {
            event.preventDefault();
            toggle(!isOpenRef.current);
          }
        }}
        aria-disabled={disabled}
        data-open={isOpen || undefined}
        className={clsx(
          label
            ? 'flex items-center gap-3 text-sm'
            : disabled
              ? 'flex size-[30px] shrink-0 items-center justify-center rounded'
              : menuIconButtonClass,
          disabled
            ? 'text-fg-muted cursor-not-allowed opacity-45'
            : label && 'hover:bg-tint/10 cursor-pointer',
          className
        )}
      >
        {icon}
        {label && (
          <span className="min-w-0">
            <span className="block truncate">{title}</span>
            {labelDetail && (
              <span className="text-fg-muted block truncate text-xs leading-tight font-normal tabular-nums">
                {labelDetail}
              </span>
            )}
          </span>
        )}
      </div>
    </MenuTooltip>
  );
  return disabled ? (
    triggerNode
  ) : (
    <Popover
      content={
        placement ? <MobileMenuPanel content={content} open={isOpen} onClose={close} /> : content
      }
      arrow={false}
      trigger="click"
      zIndex={placement ? 1100 : desktopMenuPopoverZIndex}
      placement={popoverPlacement}
      align={
        placement === 'bottom'
          ? { offset: [0, -16], overflow: { shiftX: true } }
          : placement
            ? { overflow: { adjustY: true, shiftX: true, shiftY: true } }
            : undefined
      }
      classNames={{
        root: clsx(
          overlay,
          !placement && 'nanokvm-menu-popover',
          placement === 'bottom' && 'nanokvm-sheet-popover'
        )
      }}
      open={isOpen}
      onOpenChange={toggle}
      fresh={!!fresh}
    >
      {triggerNode}
    </Popover>
  );
};
