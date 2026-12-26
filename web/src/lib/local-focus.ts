// While the remote keyboard is captured, every key goes to the host. A
// control of this interface that was reached with the keyboard is the
// exception: its keys (Enter, Space, Tab, Escape, arrows) belong to it, or
// nobody could operate it. Capture resumes when the focus leaves the control
// or the pointer is used.
//
// A control focused in any other way does not count: a click leaves the
// focus on a button, and what is typed next is still meant for the host.
//
// A modal dialog is the other exception, however it was opened: while the
// focus is inside one, the person is answering it (Tab between its buttons,
// Enter, Escape), and nothing typed there is meant for the host.
const MODAL = '[role="dialog"][aria-modal="true"], [role="alertdialog"]';

// Clicking the backdrop of a confirmation can move focus to the page
// without closing the dialog. Keep keys local until the user has answered.
const confirmations = new Set<Promise<boolean>>();

export function keepConfirmationLocal(result: Promise<boolean>) {
  confirmations.add(result);
  void result.then(() => confirmations.delete(result));
}

// What takes keys of its own: buttons, links, and the widgets that are not
// native elements (an Ant Design slider is a div with a role).
const CONTROL =
  'button, a[href], summary, input, select, textarea, [role="button"], [role="slider"], [role="switch"], [role="checkbox"], [role="radio"], [role="tab"], [role="combobox"], [role="option"], [role="menuitem"]';

// A key that a control of this interface has already used (an arrow that
// moved a slider) is not for the host either, however the control got the
// focus.
export function handledByLocalControl(event: Pick<KeyboardEvent, 'defaultPrevented' | 'target'>) {
  const target = event.target as Partial<Element> | null;
  return event.defaultPrevented && !!target?.closest?.(CONTROL);
}

// Whether a key is typed into a text field or a modal dialog of this interface,
// where a shortcut of the console must not take it.
export function typedLocally(target: EventTarget | null) {
  if (confirmations.size > 0) return true;
  return (
    target instanceof Element && !!target.closest(`input:read-write, textarea:read-write, ${MODAL}`)
  );
}

type FocusDocument = Pick<Document, 'addEventListener' | 'removeEventListener'> & {
  readonly activeElement: Element | null;
};

export function watchLocalFocus(doc: FocusDocument) {
  // What the person used last: a focus that follows a key press was reached
  // with the keyboard (Tab, or a dialog that gives the focus back).
  let keyboard = false;
  let focused: Element | null = null;
  // A control that does not own its keys and was left as the active element:
  // the window lost the focus, and brings it back to the control by itself.
  let kept: Element | null = null;

  const onKeyDown = () => {
    keyboard = true;
    kept = null;
  };
  const onPointerDown = () => {
    keyboard = false;
    focused = null;
  };
  const onFocusIn = () => {
    const element = doc.activeElement;
    focused = keyboard && element !== kept && element?.closest(CONTROL) ? element : null;
    kept = null;
  };
  const onFocusOut = () => {
    kept = focused ? null : doc.activeElement;
    focused = null;
  };

  // Capture phase: before the handlers that decide where a key goes.
  doc.addEventListener('keydown', onKeyDown, true);
  doc.addEventListener('pointerdown', onPointerDown, true);
  doc.addEventListener('focusin', onFocusIn, true);
  doc.addEventListener('focusout', onFocusOut, true);

  return {
    active: () =>
      confirmations.size > 0 ||
      (focused !== null && focused === doc.activeElement) ||
      !!doc.activeElement?.closest(MODAL),
    dispose: () => {
      doc.removeEventListener('keydown', onKeyDown, true);
      doc.removeEventListener('pointerdown', onPointerDown, true);
      doc.removeEventListener('focusin', onFocusIn, true);
      doc.removeEventListener('focusout', onFocusOut, true);
    }
  };
}
