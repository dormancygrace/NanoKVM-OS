import { ReactNode } from 'react';
import { Modal } from 'antd';

import { confirmFlow } from '@/lib/confirm-flow.ts';
import { keepConfirmationLocal } from '@/lib/local-focus.ts';

type ConfirmOptions = {
  title: ReactNode;
  content?: ReactNode;
  okText?: string;
  cancelText?: string;
  // Red confirm button for actions that cut a connection or risk the device.
  danger?: boolean;
  // Cancel is the highlighted and focused button, so Enter keeps things as
  // they are: for actions people reach by mistake, such as signing out.
  safeDefault?: boolean;
  // Runs while the dialog is still open: the confirm button shows that it
  // works, the dialog cannot be dismissed meanwhile, and it stays if this
  // rejects (lib/confirm-flow.ts).
  onConfirm?: () => Promise<void> | void;
};

// Two ways to ask, and when to use which:
// - Popconfirm, at the control itself: a small action that is easy to do
//   again or to undo by hand (remove a row of a list, restart a service). A
//   one-line question; the confirm button is red (okButtonProps danger) when
//   something is deleted.
// - confirmAction, a dialog: a change that interrupts the connection, risks
//   the device or its data, or needs a sentence of explanation.
// Do not call Modal.confirm directly.
//
// Resolves to true when confirmed. Static Modal follows the app theme
// (components/app-theme.tsx).
export const confirmAction = ({
  title,
  content,
  okText,
  cancelText,
  danger,
  safeDefault,
  onConfirm
}: ConfirmOptions) => {
  // Type and focus of Cancel; shown disabled while the action runs.
  const cancelButtonProps = safeDefault ? ({ type: 'primary' } as const) : undefined;
  const flow = confirmFlow(onConfirm, (locked) =>
    modal.update({ cancelButtonProps: { ...cancelButtonProps, disabled: locked } })
  );
  // Every way out asks the flow first, at the moment of the click or key:
  // what the dialog shows as disabled is drawn a moment later, and Ant
  // Design closes a static dialog on Escape whatever its onCancel says. So
  // its own Escape is off and the key is handled here; a confirmation has no
  // close button and ignores its mask.
  const dismiss = () => {
    if (!flow.cancel()) return;
    modal.destroy();
  };
  const onKeyDown = (event: KeyboardEvent) => {
    if (event.key === 'Tab') keepFocusInside(event);
    if (event.key !== 'Escape') return;
    event.preventDefault();
    event.stopPropagation();
    dismiss();
  };
  document.addEventListener('keydown', onKeyDown, true);
  // A failed action can be retried only on the page that asked.
  let pageGone = false;
  const leavePage = () => {
    pageGone = true;
    dismiss();
  };
  open.add(leavePage);
  void flow.result.then(() => {
    document.removeEventListener('keydown', onKeyDown, true);
    open.delete(leavePage);
  });

  const modal = Modal.confirm({
    title,
    content,
    okText,
    cancelText,
    okButtonProps: { danger, type: safeDefault ? 'default' : 'primary' },
    cancelButtonProps,
    focusable: { autoFocusButton: safeDefault ? 'cancel' : 'ok' },
    keyboard: false,
    onOk: async () => {
      try {
        await flow.ok();
      } catch (error) {
        if (pageGone) dismiss();
        throw error;
      }
    },
    // Taking the close function keeps Ant Design from closing by itself.
    // eslint-disable-next-line @typescript-eslint/no-unused-vars
    onCancel: (_close: () => void) => dismiss()
  });
  keepConfirmationLocal(flow.result);
  return flow.result;
};

const open = new Set<() => void>();

// The page that asked is gone (pages/overview): so is its question, unless
// its action runs. A static dialog does not close with the page.
export const dismissConfirmations = () => {
  for (const leavePage of [...open]) leavePage();
};

// Tab stays among the buttons of the confirmation on top: past the last one
// the focus would leave the dialog, and with the remote keyboard captured
// the next keys would go to the host with the dialog still open.
function keepFocusInside(event: KeyboardEvent) {
  const dialogs = document.querySelectorAll('.ant-modal-confirm');
  const dialog = dialogs[dialogs.length - 1];
  const buttons = [...(dialog?.querySelectorAll<HTMLElement>('button:not(:disabled)') ?? [])];
  if (buttons.length === 0) return;
  const at = buttons.indexOf(document.activeElement as HTMLElement);
  const edge = event.shiftKey ? at <= 0 : at === -1 || at === buttons.length - 1;
  if (!edge) return;
  event.preventDefault();
  event.stopPropagation();
  buttons[event.shiftKey ? buttons.length - 1 : 0].focus();
}
