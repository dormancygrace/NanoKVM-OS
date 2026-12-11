// Which buttons of the console bar are on it at once. The others are not
// gone: the More button of the bar shows them.
export const menuPresets = ['full', 'minimal', 'view'] as const;
export type MenuPreset = (typeof menuPresets)[number];

// The keys are those of the bar's items (pages/desktop/menu/index.tsx).
const primaryItems: Record<Exclude<MenuPreset, 'full'>, readonly string[]> = {
  // what controlling a computer takes: its screen, the input, a disk image, the power
  minimal: ['screen', 'control', 'keyboard', 'ctrl-alt-del', 'mouse', 'image', 'power'],
  // what watching a screen takes; control keeps the button that gives the input up
  view: ['screen', 'screenshot', 'recorder', 'audio', 'control']
};

export const isMenuPreset = (value: unknown): value is MenuPreset =>
  (menuPresets as readonly unknown[]).includes(value);

export const isPrimaryMenuItem = (preset: MenuPreset, key: string) =>
  preset === 'full' || primaryItems[preset].includes(key);
