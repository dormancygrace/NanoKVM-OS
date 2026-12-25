// The proof of the password (and second factor) that routes acting as root
// ask for: the server answers them with HTTP 403 and this code until the
// session has confirmed its credentials within a few minutes.
// Matches middleware.RecentAuthRequiredCode on the server.
export const recentAuthRequiredCode = -11;

export const RECHECK_EVENT = 'nano-kvm:recheck';
// Nobody waits for the answer any more: the dialog closes.
export const RECHECK_ABANDONED_EVENT = 'nano-kvm:recheck-abandoned';

// Whom the confirmed action gives control of: the NanoKVM, or the computer.
export type RecheckTarget = 'device' | 'computer';
export type RecheckRequest = { resolve: (confirmed: boolean) => void; target: RecheckTarget };

let pending: Promise<boolean> | null = null;
// how many of those who asked still wait for the pending answer
let asking = 0;

// Asks the user to confirm their password (RecheckDialog, mounted once for
// the whole app). Resolves true when the server accepted it; requests that
// arrive meanwhile share the same dialog. A page that asks passes a signal and
// aborts it when it is left: the dialog closes once nobody waits for it, and
// the answer is false.
export function requestRecheck(
  target: RecheckTarget = 'device',
  signal?: AbortSignal
): Promise<boolean> {
  if (signal?.aborted) return Promise.resolve(false);
  if (!pending) {
    asking = 0;
    const answer = new Promise<boolean>((resolve) => {
      window.dispatchEvent(
        new CustomEvent<RecheckRequest>(RECHECK_EVENT, { detail: { resolve, target } })
      );
    }).finally(() => {
      if (pending === answer) pending = null;
    });
    pending = answer;
  }
  const answer = pending;
  asking++;
  signal?.addEventListener(
    'abort',
    () => {
      if (pending !== answer || --asking > 0) return;
      pending = null;
      window.dispatchEvent(new Event(RECHECK_ABANDONED_EVENT));
    },
    { once: true }
  );
  return answer;
}
