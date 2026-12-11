// The course of one confirmation dialog, apart from how it is drawn
// (components/ui/confirm.ts): what its answer is, and when it may be
// dismissed.
//
// With an action to run on OK, the answer is not known while the action
// runs: it has started, so "cancelled" would be false, and it has not
// succeeded yet. For that time the dialog is locked (no Cancel, Escape or
// click outside). If the action fails the dialog is unlocked and stays, to
// be tried again or cancelled. The answer is given once.
export function confirmFlow(
  onConfirm: (() => Promise<void> | void) | undefined,
  // Asked to make the dialog impossible to dismiss, or possible again.
  setLocked: (locked: boolean) => void
) {
  let pending = false;
  let settled = false;
  let settle: (confirmed: boolean) => void = () => {};
  const result = new Promise<boolean>((resolve) => {
    settle = (confirmed) => {
      if (settled) return;
      settled = true;
      resolve(confirmed);
    };
  });

  return {
    // Resolves to true when confirmed (and the action, if any, succeeded),
    // to false when cancelled before that.
    result,
    // The OK button. Rejects when the action fails: the dialog stays open.
    async ok() {
      if (pending || settled) return;
      if (!onConfirm) {
        settle(true);
        return;
      }
      pending = true;
      setLocked(true);
      try {
        await onConfirm();
      } catch (error) {
        setLocked(false);
        throw error;
      } finally {
        pending = false;
      }
      settle(true);
    },
    // Cancel, Escape, a click outside. Says whether the dialog may close:
    // not while the action runs.
    cancel() {
      if (pending) return false;
      settle(false);
      return true;
    }
  };
}
