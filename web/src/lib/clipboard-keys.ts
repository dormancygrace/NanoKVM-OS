import type { ComputerAgent } from './computer-agent.ts';

// The keys that copy, cut and paste, as the person presses them in the
// browser and as the computer knows them.
export type ClipboardAction = 'copy' | 'cut' | 'paste';
type Keys = ReadonlySet<string> | readonly string[];

const modifierCodes = {
  Control: ['ControlLeft', 'ControlRight'],
  Shift: ['ShiftLeft', 'ShiftRight'],
  Alt: ['AltLeft', 'AltRight'],
  Meta: ['MetaLeft', 'MetaRight']
};
const isModifier = (code: string) => Object.values(modifierCodes).flat().includes(code);
const holds = (held: Keys, name: keyof typeof modifierCodes) =>
  [...held].some((code) => modifierCodes[name].includes(code));

// What the key does together with those that are held, on a keyboard of the
// browser's system. Shift is allowed as terminals and "paste as plain text"
// use it.
export function clipboardAction(code: string, held: Keys, mac: boolean): ClipboardAction | '' {
  const control = holds(held, 'Control');
  const shift = holds(held, 'Shift');
  const meta = holds(held, 'Meta');
  if (holds(held, 'Alt')) return '';
  if (code === 'Insert') {
    if (meta || control === shift) return '';
    return control ? 'copy' : 'paste';
  }
  if (mac ? !meta || control : !control || meta) return '';
  if (code === 'KeyV') return 'paste';
  if (code === 'KeyC') return 'copy';
  return code === 'KeyX' && !shift ? 'cut' : '';
}

// Whether the browser's system and the computer's copy with different keys.
export const differentKeys = (mac: boolean, system: ComputerAgent['system']) =>
  system !== '' && mac !== (system === 'macos');

// The modifiers that the action needs on a computer that copies with
// different keys. A Mac knows no Shift with Cmd+C.
export function computerModifiers(action: ClipboardAction, held: Keys, toMac: boolean): string[] {
  const shift = holds(held, 'Shift') && (action === 'paste' || !toMac);
  return [toMac ? 'MetaLeft' : 'ControlLeft', ...(shift ? ['ShiftLeft'] : [])];
}

// Presses and releases the key with exactly these modifiers while others may
// be held. A Meta that is released stays so: pressed again and released
// alone, it opens the Start menu.
export function tapKeys(
  code: string,
  modifiers: readonly string[],
  held: Keys
): ['keydown' | 'keyup', string][] {
  const before = [...held].filter(isModifier);
  const added = modifiers.filter((modifier) => !before.includes(modifier));
  const removed = before.filter((modifier) => !modifiers.includes(modifier));
  const back = removed.filter((modifier) => !modifierCodes.Meta.includes(modifier));
  return [
    // The new ones first: a Meta released alone opens the menu too.
    ...added.map((modifier) => ['keydown', modifier] as ['keydown', string]),
    ...removed.map((modifier) => ['keyup', modifier] as ['keyup', string]),
    ['keydown', code],
    ['keyup', code],
    ...back.map((modifier) => ['keydown', modifier] as ['keydown', string]),
    ...added.map((modifier) => ['keyup', modifier] as ['keyup', string])
  ];
}

// What a paste brings: files, or the text. A program that copies a picture
// of its text too (a spreadsheet) means the text; a file manager that adds
// the files' names as a text means the files.
export function pastedKind(files: number, text: string, types: readonly string[]) {
  if (files > 0 && !(text && types.includes('text/html'))) return 'files';
  return text ? 'text' : '';
}
