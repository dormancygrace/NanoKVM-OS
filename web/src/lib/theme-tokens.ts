// The semantic tokens of the two themes live in CSS: the dark ones in @theme
// of assets/styles/index.css, the light ones in assets/styles/light.css. In
// components use the utilities (text-fg, border-line, rounded-control, ...)
// or var(--color-...), which follow the theme by themselves. antd computes
// its palette in JavaScript and needs the values: this reads them from the
// root element, so they are written once.
export type Theme = 'dark' | 'light';

function read(name: string): string | undefined {
  return getComputedStyle(document.documentElement).getPropertyValue(name).trim() || undefined;
}

function readPixels(name: string): number | undefined {
  const value = Number.parseFloat(read(name) ?? '');
  return Number.isFinite(value) ? value : undefined;
}

// The tokens of the theme the root element shows now (lib/theme.ts,
// applyTheme). A token the style sheet lacks is undefined, and antd keeps
// its own value.
export function readThemeTokens() {
  return {
    fgMuted: read('--color-fg-muted'), // descriptions, captions; lowest contrast for information
    success: read('--color-success'),
    warning: read('--color-warning'),
    danger: read('--color-danger'),
    info: read('--color-info'),
    radiusControl: readPixels('--radius-control'),
    radiusPanel: readPixels('--radius-panel')
  };
}
