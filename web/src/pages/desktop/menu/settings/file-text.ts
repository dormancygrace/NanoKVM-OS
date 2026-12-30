import { useTranslation } from 'react-i18next';

const shared = 'settings.usb.userDisk.files.';

export const formatBytes = (value: number) => {
  if (value >= 1073741824) return (value / 1073741824).toFixed(1) + ' GiB';
  if (value >= 1048576) return (value / 1048576).toFixed(1) + ' MiB';
  return (value / 1024).toFixed(1) + ' KiB';
};

// The server's reasons in words.
const reasons = [
  'host',
  'busy',
  'path',
  'exists',
  'missing',
  'space',
  'notEmpty',
  'inUse',
  'unavailable',
  'tooLarge',
  'readOnly',
  'inside',
  'partial',
  'skipped',
  'tooMany',
  'changed',
  'shared',
  'noDrive',
  'usbOff',
  'locked',
  'imageTooLarge',
  'imageChanged',
  'damaged',
  'verify',
  'noRelease',
  'offline',
  'canceled',
  'checking',
  'password',
  'logFolder',
  'crashFolder',
  'clock',
  'takeBack'
];
// texts: a key prefix whose keys replace the user disk's where they exist.
export const useFileError = (texts?: string) => {
  const { t } = useTranslation();
  return (reason: string) => {
    const key = 'errors.' + (reasons.includes(reason) ? reason : 'io');
    return t(texts ? [texts + key, shared + key] : shared + key);
  };
};
