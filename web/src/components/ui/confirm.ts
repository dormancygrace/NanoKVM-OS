import { ReactNode } from 'react';
import { Modal } from 'antd';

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
  // works, and the dialog stays if this rejects.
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
}: ConfirmOptions) =>
  new Promise<boolean>((resolve) => {
    Modal.confirm({
      title,
      content,
      okText,
      cancelText,
      okButtonProps: { danger, type: safeDefault ? 'default' : 'primary' },
      cancelButtonProps: safeDefault ? { type: 'primary' } : undefined,
      focusable: { autoFocusButton: safeDefault ? 'cancel' : 'ok' },
      onOk: async () => {
        await onConfirm?.();
        resolve(true);
      },
      onCancel: () => resolve(false)
    });
  });
