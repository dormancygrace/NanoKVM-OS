// Widths of dialogs, in pixels: pass one as a Modal's width instead of a
// number of its own. antd's default (520) is "medium" and needs no width.
export const dialogWidth = {
  // one question, a few fields
  small: 400,
  medium: 520,
  // a form with columns, a list with details
  large: 640,
  // text to read, pictures side by side
  wide: 720,
  // a log, a preview of the screen
  extraWide: 800
} as const;
