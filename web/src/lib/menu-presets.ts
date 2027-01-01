// Which buttons of the console bar are on it at once. The others are not
// gone: the More button of the bar shows them.
// main: what a session uses; full: every button; minimal and view: one task.
export const menuPresets = ['main', 'full', 'minimal', 'view'] as const;
export type MenuPreset = (typeof menuPresets)[number];
export const defaultMenuPreset: MenuPreset = 'main';

// The keys are those of the bar's items (pages/desktop/menu/index.tsx).
// What main keeps behind the More button: tools opened now and then, each
// with a page or a place of its own elsewhere.
const mainSecondary: readonly string[] = [
  'recorder',
  'screen-text',
  'usb',
  'terminal',
  'computer-log',
  'script',
  'picoclaw',
  'theme'
];
const primaryItems: Record<'minimal' | 'view', readonly string[]> = {
  // what controlling a computer takes: its screen, the input, a disk image, the power
  minimal: ['screen', 'control', 'keyboard', 'ctrl-alt-del', 'mouse', 'image', 'power'],
  // what watching a screen takes; control keeps the button that gives the input up
  view: ['screen', 'screenshot', 'recorder', 'audio', 'control']
};

export const isMenuPreset = (value: unknown): value is MenuPreset =>
  (menuPresets as readonly unknown[]).includes(value);

export const isPrimaryMenuItem = (preset: MenuPreset, key: string) =>
  preset === 'full' ||
  (preset === 'main' ? !mainSecondary.includes(key) : primaryItems[preset].includes(key));
