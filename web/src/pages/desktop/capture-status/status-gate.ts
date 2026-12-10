import { CAPTURE_NO_IMAGE, isHdmiSignalLost, type CaptureStatus } from './model';

// A single failed encode is not a persistent display failure. Keep the last
// picture while it recovers, but show an outage even if no further status arrives.
const TRANSIENT_CAPTURE_ERROR_DELAY_MS = 500;

function isTransient(status: CaptureStatus) {
  return (
    status.result === -2 ||
    status.result === -3 ||
    (status.result === CAPTURE_NO_IMAGE && !isHdmiSignalLost(status))
  );
}

export function createCaptureStatusGate(
  publish: (status: CaptureStatus | null) => void,
  schedule: (callback: () => void, delay: number) => ReturnType<typeof setTimeout> = setTimeout,
  cancel: (timer: ReturnType<typeof setTimeout>) => void = clearTimeout
) {
  let timer: ReturnType<typeof setTimeout> | undefined;
  let pending: CaptureStatus | null = null;
  let shown: CaptureStatus | null = null;
  const clear = () => {
    if (timer !== undefined) cancel(timer);
    timer = undefined;
    pending = null;
  };
  return {
    accept(status: CaptureStatus) {
      if (status.ok) {
        clear();
        shown = null;
        publish(null);
      } else if (isTransient(status) && (!shown || isHdmiSignalLost(shown))) {
        // Returning HDMI can miss frames before the first one: keep the signal
        // loss on screen for the same delay.
        pending = status;
        if (timer === undefined) {
          timer = schedule(() => {
            timer = undefined;
            shown = pending;
            publish(pending);
            pending = null;
          }, TRANSIENT_CAPTURE_ERROR_DELAY_MS);
        }
      } else {
        clear();
        shown = status;
        publish(status);
      }
    },
    dispose: clear
  };
}
