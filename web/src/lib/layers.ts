// What lies over what on the remote console, lowest first. Give a fixed
// element its place with style={{ zIndex: layer.name }}: a number written
// into a class (z-990) cannot be compared with the others at a glance.
//
// antd's own layers, for orientation: a dialog and its mask 1000, a
// popover 1030, a tooltip 1070, a message 2010.
export const layer = {
  // "Control is off" at the top of the screen.
  controlNotice: 900,
  // Where the agent is acting on the screen.
  agentAction: 950,
  // The files on their way to the computer.
  computerFiles: 970,
  // The agent's panel on a phone.
  agentPanel: 980,
  // "The video stopped" with its way out.
  videoRecovery: 990,
  // The on-screen keyboard, and the console bar while that keyboard is open
  // (998, pages/desktop/menu/index.tsx).
  virtualKeyboard: 999,
  // The menus of the console bar on a desktop: over the keyboard, under the
  // bar itself.
  barMenu: 999,
  // The console bar (pages/desktop/menu/index.tsx).
  bar: 1000,
  // The bar's menus on a phone, and the tools that take over the whole
  // screen: picking a region, reading text from the screen.
  screenTool: 1100,
  screenToolMark: 1110,
  screenToolBar: 1120,
  // Files dragged over the page.
  computerDrop: 1130,
  // The keys being recorded: over everything, dialogs included.
  keyRecorder: 9999
} as const;
