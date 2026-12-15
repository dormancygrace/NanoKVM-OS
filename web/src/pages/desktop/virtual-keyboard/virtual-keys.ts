// TODO: refactor it

// main keys
export const keyboardOptions = {
  theme: 'simple-keyboard hg-theme-default',
  baseClass: 'simple-keyboard-main',
  layout: {
    default: [
      '{escape} F1 F2 F3 F4 F5 F6 F7 F8 F9 F10 F11 F12',
      'Backquote Digit1 Digit2 Digit3 Digit4 Digit5 Digit6 Digit7 Digit8 Digit9 Digit0 Minus Equal {backspace}',
      '{tab} KeyQ KeyW KeyE KeyR KeyT KeyY KeyU KeyI KeyO KeyP BracketLeft BracketRight Backslash',
      '{capslock} KeyA KeyS KeyD KeyF KeyG KeyH KeyJ KeyK KeyL Semicolon Quote {enter}',
      '{shiftleft} KeyZ KeyX KeyC KeyV KeyB KeyN KeyM Comma Period Slash {shiftright}',
      '{controlleft} {winleft} {altleft} {space} {altright} {winright} {menu} {controlright}'
    ],
    mac: [
      '{escape} F1 F2 F3 F4 F5 F6 F7 F8 F9 F10 F11 F12',
      'Backquote Digit1 Digit2 Digit3 Digit4 Digit5 Digit6 Digit7 Digit8 Digit9 Digit0 Minus Equal {backspace}',
      '{tab} KeyQ KeyW KeyE KeyR KeyT KeyY KeyU KeyI KeyO KeyP BracketLeft BracketRight Backslash',
      '{capslock} KeyA KeyS KeyD KeyF KeyG KeyH KeyJ KeyK KeyL Semicolon Quote {enter}',
      '{shiftleft} KeyZ KeyX KeyC KeyV KeyB KeyN KeyM Comma Period Slash {shiftright}',
      '{controlleft} {altleft} {metaleft} {space} {metaright} {altright}'
    ],
    rus: [
      '{escape} F1 F2 F3 F4 F5 F6 F7 F8 F9 F10 F11 F12',
      'Backquote Digit1 Digit2 Digit3 Digit4 Digit5 Digit6 Digit7 Digit8 Digit9 Digit0 Minus Equal {backspace}',
      '{tab} RusQ RusW RusE RusR RusT RusY RusU RusI RusO RusP RusBracketLeft RusBracketRight RusBackslash',
      '{capslock} RusA RusS RusD RusF RusG RusH RusJ RusK RusL RusSemicolon RusQuote {enter}',
      '{shiftleft} RusZ RusX RusC RusV RusB RusN RusM RusComma RusPeriod RusSlash {shiftright}',
      '{controlleft} {winleft} {altleft} {space} {altright} {winright} {menu} {controlright}'
    ],
    qwertz: [
      '{escape} F1 F2 F3 F4 F5 F6 F7 F8 F9 F10 F11 F12',
      'Backquote_qwertz Digit1_qwertz Digit2_qwertz Digit3_qwertz Digit4_qwertz Digit5_qwertz Digit6_qwertz Digit7_qwertz Digit8_qwertz Digit9_qwertz Digit0_qwertz Minus_qwertz Equal_qwertz {backspace}',
      '{tab} KeyQ_qwertz KeyW KeyE_qwertz KeyR KeyT KeyZ_qwertz KeyU KeyI KeyO KeyP BracketLeft_qwertz BracketRight_qwertz',
      '{capslock} KeyA KeyS KeyD KeyF KeyG KeyH KeyJ KeyK KeyL Semicolon_qwertz Quote_qwertz Backslash_qwertz {enter}',
      '{shiftleft} IntlBackslash_qwertz KeyY_qwertz KeyX KeyC KeyV KeyB KeyN KeyM Comma_qwertz Period_qwertz Slash_qwertz {shiftright}',
      '{controlleft_qwertz} {winleft} {altleft} {space} {altright_qwertz} {winright} {menu} {controlright_qwertz}'
    ],
    azerty: [
      '{escape} F1 F2 F3 F4 F5 F6 F7 F8 F9 F10 F11 F12',
      'Backquote_azerty Digit1_azerty Digit2_azerty Digit3_azerty Digit4_azerty Digit5_azerty Digit6_azerty Digit7_azerty Digit8_azerty Digit9_azerty Digit0_azerty Minus_azerty Equal_azerty {backspace}',
      '{tab} KeyA_azerty KeyZ_azerty KeyE_azerty KeyR_azerty KeyT_azerty KeyY_azerty KeyU_azerty KeyI_azerty KeyO_azerty KeyP_azerty BracketLeft_azerty BracketRight_azerty Backslash_azerty',
      '{capslock} KeyQ_azerty KeyS_azerty KeyD_azerty KeyF_azerty KeyG_azerty KeyH_azerty KeyJ_azerty KeyK_azerty KeyL_azerty Semicolon_azerty Quote_azerty {enter}',
      '{shiftleft} KeyW_azerty KeyX_azerty KeyC_azerty KeyV_azerty KeyB_azerty KeyN_azerty KeyM_azerty Comma_azerty Period_azerty Slash_azerty {shiftright}',
      '{controlleft} {winleft} {altleft} {space} {altright} {winright} {menu} {controlright}'
    ],
    ko: [
      '{escape} F1 F2 F3 F4 F5 F6 F7 F8 F9 F10 F11 F12',
      'Backquote_ko Digit1_ko Digit2_ko Digit3_ko Digit4_ko Digit5_ko Digit6_ko Digit7_ko Digit8_ko Digit9_ko Digit0_ko Minus_ko Equal_ko {backspace}',
      '{tab} KeyQ_ko KeyW_ko KeyE_ko KeyR_ko KeyT_ko KeyY_ko KeyU_ko KeyI_ko KeyO_ko KeyP_ko BracketLeft_ko BracketRight_ko Backslash_ko',
      '{capslock} KeyA_ko KeyS_ko KeyD_ko KeyF_ko KeyG_ko KeyH_ko KeyJ_ko KeyK_ko KeyL_ko Semicolon_ko Quote_ko {enter}',
      '{shiftleft} KeyZ_ko KeyX_ko KeyC_ko KeyV_ko KeyB_ko KeyN_ko KeyM_ko Comma_ko Period_ko Slash_ko {shiftright}',
      '{controlleft} {winleft} {altleft} {space} {altright} {winright} {menu} {controlright}'
    ],
    // JIS (106/109 keys): 半角/全角 left of 1, ¥ right of ^, ] beside Enter (Non-US #), ろ left of the right Shift,
    // 無変換, 変換 and かな around the space bar.
    ja: [
      '{escape} F1 F2 F3 F4 F5 F6 F7 F8 F9 F10 F11 F12',
      'Backquote_ja Digit1_ja Digit2_ja Digit3_ja Digit4_ja Digit5_ja Digit6_ja Digit7_ja Digit8_ja Digit9_ja Digit0_ja Minus_ja Equal_ja IntlYen_ja {backspace}',
      '{tab} KeyQ_ja KeyW_ja KeyE_ja KeyR_ja KeyT_ja KeyY_ja KeyU_ja KeyI_ja KeyO_ja KeyP_ja BracketLeft_ja BracketRight_ja',
      '{capslock} KeyA_ja KeyS_ja KeyD_ja KeyF_ja KeyG_ja KeyH_ja KeyJ_ja KeyK_ja KeyL_ja Semicolon_ja Quote_ja IntlHash_ja {enter}',
      '{shiftleft} KeyZ_ja KeyX_ja KeyC_ja KeyV_ja KeyB_ja KeyN_ja KeyM_ja Comma_ja Period_ja Slash_ja IntlRo_ja {shiftright}',
      '{controlleft} {winleft} {altleft} NonConvert_ja {space} Convert_ja KanaMode_ja {altright} {winright} {menu} {controlright}'
    ],
    // Spanish (ISO): the AltGr characters are shown under each key.
    es: [
      '{escape} F1 F2 F3 F4 F5 F6 F7 F8 F9 F10 F11 F12',
      'Backquote_es Digit1_es Digit2_es Digit3_es Digit4_es Digit5_es Digit6_es Digit7_es Digit8_es Digit9_es Digit0_es Minus_es Equal_es {backspace}',
      '{tab} KeyQ KeyW KeyE_es KeyR KeyT KeyY KeyU KeyI KeyO KeyP BracketLeft_es BracketRight_es',
      '{capslock} KeyA KeyS KeyD KeyF KeyG KeyH KeyJ KeyK KeyL Semicolon_es Quote_es Backslash_es {enter}',
      '{shiftleft} IntlBackslash_es KeyZ KeyX KeyC KeyV KeyB KeyN KeyM Comma_es Period_es Slash_es {shiftright}',
      '{controlleft} {winleft} {altleft} {space} {altgr} {winright} {menu} {controlright}'
    ],
    // Italian (ISO).
    it: [
      '{escape} F1 F2 F3 F4 F5 F6 F7 F8 F9 F10 F11 F12',
      'Backquote_it Digit1_it Digit2_it Digit3_it Digit4_it Digit5_it Digit6_it Digit7_it Digit8_it Digit9_it Digit0_it Minus_it Equal_it {backspace}',
      '{tab} KeyQ KeyW KeyE_it KeyR KeyT KeyY KeyU KeyI KeyO KeyP BracketLeft_it BracketRight_it',
      '{capslock} KeyA KeyS KeyD KeyF KeyG KeyH KeyJ KeyK KeyL Semicolon_it Quote_it Backslash_it {enter}',
      '{shiftleft} IntlBackslash_it KeyZ KeyX KeyC KeyV KeyB KeyN KeyM Comma_it Period_it Slash_it {shiftright}',
      '{controlleft} {winleft} {altleft} {space} {altgr} {winright} {menu} {controlright}'
    ]
  } as Record<string, string[]>,
  display: {
    '{escape}': 'Esc',
    Backquote: '~<br/>`',
    Digit1: '!<br/>1',
    Digit2: '@<br/>2',
    Digit3: '#<br/>3',
    Digit4: '$<br/>4',
    Digit5: '%<br/>5',
    Digit6: '^<br/>6',
    Digit7: '&<br/>7',
    Digit8: '*<br/>8',
    Digit9: '(<br/>9',
    Digit0: ')<br/>0',
    Minus: '_<br/>-',
    Equal: '+<br/>=',
    '{backspace}': 'Backspace',

    Backquote_qwertz: '^<br/>°',
    Digit1_qwertz: '1<br/>!',
    Digit2_qwertz: '2<br/>"',
    Digit3_qwertz: '3<br/>§',
    Digit4_qwertz: '4<br/>$',
    Digit5_qwertz: '5<br/>%',
    Digit6_qwertz: '6<br/>&',
    Digit7_qwertz: '7{/',
    Digit8_qwertz: '8[(',
    Digit9_qwertz: '9])',
    Digit0_qwertz: '0}=',
    Minus_qwertz: 'ß\\?',
    Equal_qwertz: '´<br/>`',

    KeyY_qwertz: 'Y',
    KeyZ_qwertz: 'Z',

    KeyQ_qwertz: 'Q<br/>@',
    KeyE_qwertz: 'E<br/>€',
    BracketRight_qwertz: '+~*',
    Backslash_qwertz: "#<br/>'",
    IntlBackslash_qwertz: '<|>',
    Comma_qwertz: ',<br/>;',
    Period_qwertz: '.<br/>:',
    Slash_qwertz: '-<br/>_',
    '{controlleft_qwertz}': 'STRG',
    '{altright_qwertz}': 'ALT GR',
    '{controlright_qwertz}': 'STRG',

    BracketLeft_qwertz: 'Ü',
    Semicolon_qwertz: 'Ö',
    Quote_qwertz: 'Ä',

    '{tab}': 'Tab',
    KeyQ: 'Q',
    KeyW: 'W',
    KeyE: 'E',
    KeyR: 'R',
    KeyT: 'T',
    KeyY: 'Y',
    KeyU: 'U',
    KeyI: 'I',
    KeyO: 'O',
    KeyP: 'P',
    BracketLeft: '{<br/>[',
    BracketRight: '}<br/>]',
    Backslash: '|<br>\\',

    '{capslock}': 'Caps',
    KeyA: 'A',
    KeyS: 'S',
    KeyD: 'D',
    KeyF: 'F',
    KeyG: 'G',
    KeyH: 'H',
    KeyJ: 'J',
    KeyK: 'K',
    KeyL: 'L',
    Semicolon: ':<br/>;',
    Quote: '"<br/>\'',
    '{enter}': 'Enter',

    '{shiftleft}': 'Shift',
    KeyZ: 'Z',
    KeyX: 'X',
    KeyC: 'C',
    KeyV: 'V',
    KeyB: 'B',
    KeyN: 'N',
    KeyM: 'M',
    Comma: '<<br/>,',
    Period: '><br/>.',
    Slash: '?<br/>/',
    '{shiftright}': 'Shift',

    '{controlleft}': 'Ctrl',
    '{altleft}': 'Alt',
    '{metaleft}': 'Cmd',
    '{winleft}': 'Win',
    '{space}': 'Space',
    '{metaright}': 'Cmd',
    '{winright}': 'Win',
    '{altright}': 'Alt',
    '{menu}': 'Menu',
    '{controlright}': 'Ctrl',

    RusQ: 'Й',
    RusW: 'Ц',
    RusE: 'У',
    RusR: 'К',
    RusT: 'Е',
    RusY: 'Н',
    RusU: 'Г',
    RusI: 'Ш',
    RusO: 'Щ',
    RusP: 'З',
    RusBracketLeft: 'Х',
    RusBracketRight: 'Ъ',
    RusBackslash: '/<br>\\',

    RusA: 'Ф',
    RusS: 'Ы',
    RusD: 'В',
    RusF: 'А',
    RusG: 'П',
    RusH: 'Р',
    RusJ: 'О',
    RusK: 'Л',
    RusL: 'Д',
    RusSemicolon: 'Ж',
    RusQuote: 'Э',

    RusZ: 'Я',
    RusX: 'Ч',
    RusC: 'С',
    RusV: 'М',
    RusB: 'И',
    RusN: 'Т',
    RusM: 'Ь',
    RusComma: 'Б',
    RusPeriod: 'Ю',
    RusSlash: ',<br/>.',

    // Korean (2-set) display
    Backquote_ko: '`',
    Digit1_ko: '1',
    Digit2_ko: '2',
    Digit3_ko: '3',
    Digit4_ko: '4',
    Digit5_ko: '5',
    Digit6_ko: '6',
    Digit7_ko: '7',
    Digit8_ko: '8',
    Digit9_ko: '9',
    Digit0_ko: '0',
    Minus_ko: '-',
    Equal_ko: '=',

    KeyQ_ko: 'ㅂ',
    KeyW_ko: 'ㅈ',
    KeyE_ko: 'ㄷ',
    KeyR_ko: 'ㄱ',
    KeyT_ko: 'ㅅ',
    KeyY_ko: 'ㅛ',
    KeyU_ko: 'ㅕ',
    KeyI_ko: 'ㅑ',
    KeyO_ko: 'ㅐ',
    KeyP_ko: 'ㅔ',
    BracketLeft_ko: '[',
    BracketRight_ko: ']',
    Backslash_ko: '\\',

    KeyA_ko: 'ㅁ',
    KeyS_ko: 'ㄴ',
    KeyD_ko: 'ㅇ',
    KeyF_ko: 'ㄹ',
    KeyG_ko: 'ㅎ',
    KeyH_ko: 'ㅗ',
    KeyJ_ko: 'ㅓ',
    KeyK_ko: 'ㅏ',
    KeyL_ko: 'ㅣ',
    Semicolon_ko: ';',
    Quote_ko: "'",

    KeyZ_ko: 'ㅋ',
    KeyX_ko: 'ㅌ',
    KeyC_ko: 'ㅊ',
    KeyV_ko: 'ㅍ',
    KeyB_ko: 'ㅠ',
    KeyN_ko: 'ㅜ',
    KeyM_ko: 'ㅡ',
    Comma_ko: ',',
    Period_ko: '.',
    Slash_ko: '/',

    // Japanese JIS display: the symbols of the JIS legends, a representative hiragana per letter key
    Backquote_ja: '半角/<br/>全角',
    Digit1_ja: '!<br/>1',
    Digit2_ja: '"<br/>2',
    Digit3_ja: '#<br/>3',
    Digit4_ja: '$<br/>4',
    Digit5_ja: '%<br/>5',
    Digit6_ja: '&<br/>6',
    Digit7_ja: "'<br/>7",
    Digit8_ja: '(<br/>8',
    Digit9_ja: ')<br/>9',
    Digit0_ja: '0',
    Minus_ja: '=<br/>-',
    Equal_ja: '~<br/>^',
    IntlYen_ja: '|<br/>¥',

    KeyQ_ja: 'た',
    KeyW_ja: 'て',
    KeyE_ja: 'い',
    KeyR_ja: 'す',
    KeyT_ja: 'か',
    KeyY_ja: 'ん',
    KeyU_ja: 'な',
    KeyI_ja: 'に',
    KeyO_ja: 'ら',
    KeyP_ja: 'せ',
    BracketLeft_ja: '`<br/>@',
    BracketRight_ja: '{<br/>[',

    KeyA_ja: 'ち',
    KeyS_ja: 'と',
    KeyD_ja: 'し',
    KeyF_ja: 'は',
    KeyG_ja: 'き',
    KeyH_ja: 'く',
    KeyJ_ja: 'ま',
    KeyK_ja: 'の',
    KeyL_ja: 'り',
    Semicolon_ja: '+<br/>;',
    Quote_ja: '*<br/>:',
    IntlHash_ja: '}<br/>]',

    KeyZ_ja: 'つ',
    KeyX_ja: 'さ',
    KeyC_ja: 'そ',
    KeyV_ja: 'ひ',
    KeyB_ja: 'こ',
    KeyN_ja: 'み',
    KeyM_ja: 'も',
    Comma_ja: '<<br/>,',
    Period_ja: '><br/>.',
    Slash_ja: '?<br/>/',
    IntlRo_ja: '_<br/>\\ ろ',
    NonConvert_ja: '無変換',
    Convert_ja: '変換',
    KanaMode_ja: 'かな',
    Lang2_ja: '英数',
    Lang1_ja: 'かな',

    // Spanish display: shifted above, unshifted below, AltGr after it
    Backquote_es: 'ª<br/>º \\',
    Digit1_es: '!<br/>1 |',
    Digit2_es: '"<br/>2 @',
    Digit3_es: '·<br/>3 #',
    Digit4_es: '$<br/>4 ~',
    Digit5_es: '%<br/>5',
    Digit6_es: '&<br/>6 ¬',
    Digit7_es: '/<br/>7',
    Digit8_es: '(<br/>8',
    Digit9_es: ')<br/>9',
    Digit0_es: '=<br/>0',
    Minus_es: "?<br/>'",
    Equal_es: '¿<br/>¡',
    KeyE_es: 'E<br/>€',
    BracketLeft_es: '^<br/>` [',
    BracketRight_es: '*<br/>+ ]',
    Semicolon_es: 'Ñ',
    Quote_es: '¨<br/>´ {',
    Backslash_es: 'Ç<br/>}',
    IntlBackslash_es: '&#62;<br/>&#60;',
    Comma_es: ';<br/>,',
    Period_es: ':<br/>.',
    Slash_es: '_<br/>-',

    // Italian display
    Backquote_it: '|<br/>\\',
    Digit1_it: '!<br/>1',
    Digit2_it: '"<br/>2',
    Digit3_it: '£<br/>3',
    Digit4_it: '$<br/>4',
    Digit5_it: '%<br/>5',
    Digit6_it: '&<br/>6',
    Digit7_it: '/<br/>7',
    Digit8_it: '(<br/>8',
    Digit9_it: ')<br/>9',
    Digit0_it: '=<br/>0',
    Minus_it: "?<br/>'",
    Equal_it: '^<br/>ì',
    KeyE_it: 'E<br/>€',
    BracketLeft_it: 'é<br/>è [{',
    BracketRight_it: '*<br/>+ ]}',
    Semicolon_it: 'ç<br/>ò @',
    Quote_it: '°<br/>à #',
    Backslash_it: '§<br/>ù',
    IntlBackslash_it: '&#62;<br/>&#60;',
    Comma_it: ';<br/>,',
    Period_it: ':<br/>.',
    Slash_it: '_<br/>-',
    '{altgr}': 'AltGr',

    // AZERTY specific display keys
    // Row 1
    Backquote_azerty: '&#60;<br/>&#62;',
    Digit1_azerty: '&<br/>1',
    Digit2_azerty: 'é<br/>2',
    Digit3_azerty: '"<br/>#',
    Digit4_azerty: "'<br/>{",
    Digit5_azerty: '(<br/>[',
    Digit6_azerty: '-<br/>|',
    Digit7_azerty: 'è<br/>`',
    Digit8_azerty: '_<br/>\\',
    Digit9_azerty: 'ç<br/>^',
    Digit0_azerty: 'à<br/>@',
    Minus_azerty: ')<br/>]',
    Equal_azerty: '=<br/>}',

    // Row 2
    KeyA_azerty: 'A',
    KeyZ_azerty: 'Z',
    KeyE_azerty: 'E<br/>€',
    KeyR_azerty: 'R',
    KeyT_azerty: 'T',
    KeyY_azerty: 'Y',
    KeyU_azerty: 'U',
    KeyI_azerty: 'I',
    KeyO_azerty: 'O',
    KeyP_azerty: 'P',
    BracketLeft_azerty: '¨<br/>^',
    BracketRight_azerty: '£<br/>$',
    Backslash_azerty: 'µ<br/>*',

    // Row 3
    KeyQ_azerty: 'Q',
    KeyS_azerty: 'S',
    KeyD_azerty: 'D',
    KeyF_azerty: 'F',
    KeyG_azerty: 'G',
    KeyH_azerty: 'H',
    KeyJ_azerty: 'J',
    KeyK_azerty: 'K',
    KeyL_azerty: 'L',
    Semicolon_azerty: 'M',
    Quote_azerty: '%<br/>ù',

    // Row 4
    KeyW_azerty: 'W',
    KeyX_azerty: 'X',
    KeyC_azerty: 'C',
    KeyV_azerty: 'V',
    KeyB_azerty: 'B',
    KeyN_azerty: 'N',
    KeyM_azerty: '?<br/>,',
    Comma_azerty: '.<br/>;',
    Period_azerty: '/<br/>:',
    Slash_azerty: '§<br/>!'
  },
  // Enable layout-specific display
  mergeDisplay: true,
  layoutCandidates: {
    default: 'default',
    shift: 'shift',
    azerty: 'azerty'
  }
  // ...remaining options...
};

// A Mac host gets every layout with the Mac bottom row (Control, Option, Command): <layout>_mac, and mac for the
// US layout. A Mac JIS keyboard has 英数 and かな beside the space bar instead of 無変換, 変換 and かな.
const macBottomRows: Record<string, string> = {
  qwertz: '{controlleft_qwertz} {altleft} {metaleft} {space} {metaright} {altright_qwertz}',
  ja: '{controlleft} {altleft} {metaleft} Lang2_ja {space} Lang1_ja {metaright} {altright}'
};
const macBottomRow = '{controlleft} {altleft} {metaleft} {space} {metaright} {altright}';
for (const name of ['rus', 'qwertz', 'azerty', 'ko', 'ja', 'es', 'it']) {
  const rows = keyboardOptions.layout[name];
  keyboardOptions.layout[`${name}_mac`] = [
    ...rows.slice(0, -1),
    macBottomRows[name] ?? macBottomRow
  ];
}

// The layout to show for a layout name and the host's system.
export function layoutForHost(name: string, hostOs: string) {
  if (hostOs !== 'mac') return name;
  if (name === 'default') return 'mac';
  return keyboardOptions.layout[`${name}_mac`] ? `${name}_mac` : name;
}

// control keys
export const keyboardControlPadOptions = {
  theme: 'simple-keyboard hg-theme-default',
  baseClass: 'simple-keyboard-control',
  layout: {
    default: [
      '{prtscr} {scrolllock} {pause}',
      '{insert} {home} {pageup}',
      '{delete} {end} {pagedown}',
      '{numlock}'
    ],
    mac: ['{prtscr} {clear} {pause}', '{insert} {home} {pageup}', '{delete} {end} {pagedown}']
  },

  display: {
    '{prtscr}': 'PrtScr',
    '{scrolllock}': 'Scroll',
    '{numlock}': 'Num',
    '{clear}': 'Clear',
    '{pause}': 'Pause',
    '{insert}': 'Ins',
    '{home}': 'Home',
    '{pageup}': 'PgUp',
    '{delete}': 'Del',
    '{end}': 'End',
    '{pagedown}': 'PgDn'
  }
};

// arrow keys
export const keyboardArrowsOptions = {
  theme: 'simple-keyboard hg-theme-default',
  baseClass: 'simple-keyboard-arrows',
  layout: {
    default: ['{arrowup}', '{arrowleft} {arrowdown} {arrowright}']
  }
};

// keys require special mapping
export const specialKeyMap = new Map([
  ['{escape}', 'Escape'],
  ['{backspace}', 'Backspace'],
  ['{tab}', 'Tab'],
  ['{capslock}', 'CapsLock'],
  ['{enter}', 'Enter'],
  ['{shiftleft}', 'ShiftLeft'],
  ['{shiftright}', 'ShiftRight'],
  ['{controlleft}', 'ControlLeft'],
  ['{controlright}', 'ControlRight'],
  ['{altleft}', 'AltLeft'],
  ['{metaleft}', 'MetaLeft'],
  ['{winleft}', 'MetaLeft'],
  ['{space}', 'Space'],
  ['{metaright}', 'MetaRight'],
  ['{winright}', 'MetaRight'],
  ['{altright}', 'AltRight'],
  ['{prtscr}', 'PrintScreen'],
  ['{scrolllock}', 'ScrollLock'],
  ['{numlock}', 'NumLock'],
  ['{clear}', 'NumLock'],
  ['{pause}', 'Pause'],
  ['{insert}', 'Insert'],
  ['{home}', 'Home'],
  ['{pageup}', 'PageUp'],
  ['{delete}', 'Delete'],
  ['{end}', 'End'],
  ['{pagedown}', 'PageDown'],
  ['{arrowright}', 'ArrowRight'],
  ['{arrowleft}', 'ArrowLeft'],
  ['{arrowdown}', 'ArrowDown'],
  ['{arrowup}', 'ArrowUp'],

  ['{altgr}', 'AltRight'],
  ['{menu}', 'ContextMenu'],

  //DE
  ['{controlleft_qwertz}', 'ControlLeft'],
  ['{controlright_qwertz}', 'ControlRight'],
  ['{altright_qwertz}', 'AltRight']
]);

// modifier keys
export const modifierKeys = [
  '{shiftleft}',
  '{controlleft}',
  '{altleft}',
  '{metaleft}',
  '{winleft}',
  '{shiftright}',
  '{controlright}',
  '{altright}',
  '{metaright}',
  '{winright}',
  '{altgr}',

  // DE-spezifische Modifier-Tokens (für qwertz-Layout)
  '{controlleft_qwertz}',
  '{controlright_qwertz}',
  '{altright_qwertz}'
];

// double line display buttons
export const doubleKeys = [
  'Backquote',
  'Digit1',
  'Digit2',
  'Digit3',
  'Digit4',
  'Digit5',
  'Digit6',
  'Digit7',
  'Digit8',
  'Digit9',
  'Digit0',
  'Minus',
  'Equal',
  'BracketLeft',
  'BracketRight',
  'Backslash',
  'Semicolon',
  'Quote',
  'Comma',
  'Period',
  'Slash'
];
