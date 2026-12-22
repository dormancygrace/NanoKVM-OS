type UsbInputStatus = {
  available: boolean;
  keyboard: boolean;
  relative: boolean;
  absolute: boolean;
  // what carries the input: the USB gadget, or a CH9329 on a serial port
  backend: 'gadget' | 'ch9329';
  horizontalWheel: boolean;
};
export const noUsbInput: UsbInputStatus = {
  available: false,
  keyboard: false,
  relative: false,
  absolute: false,
  backend: 'gadget',
  horizontalWheel: true
};
export function parseUsbInput(value: unknown): UsbInputStatus {
  if (!value || typeof value !== 'object') return noUsbInput;
  const data = value as Partial<UsbInputStatus>;
  const keyboard = data.keyboard === true;
  const relative = data.relative === true;
  const absolute = data.absolute === true;
  return {
    available: keyboard || relative || absolute,
    keyboard,
    relative,
    absolute,
    backend: data.backend === 'ch9329' ? 'ch9329' : 'gadget',
    // an older server does not say: the gadget has it
    horizontalWheel: data.horizontalWheel !== false
  };
}
export function availableMouseMode(preferred: string, status: UsbInputStatus) {
  if (preferred === 'relative' && status.relative) return 'relative';
  if (status.absolute) return 'absolute';
  return status.relative ? 'relative' : null;
}
