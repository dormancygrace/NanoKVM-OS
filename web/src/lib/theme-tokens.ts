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

type ThemeTokens = {
  fgMuted?: string; // descriptions, captions; lowest contrast for information
  success?: string;
  warning?: string;
  danger?: string;
  info?: string;
  radiusControl?: number;
  radiusPanel?: number;
};

// The tokens of the theme the root element shows now. A token the style
// sheet lacks is undefined.
function readThemeTokens(): ThemeTokens {
  return {
    fgMuted: read('--color-fg-muted'),
    success: read('--color-success'),
    warning: read('--color-warning'),
    danger: read('--color-danger'),
    info: read('--color-info'),
    radiusControl: readPixels('--radius-control'),
    radiusPanel: readPixels('--radius-panel')
  };
}

// The tokens as they were when the theme was last applied (lib/theme.ts,
// applyTheme), for useSyncExternalStore: the root attribute and what antd
// gets change together, at a committed change of theme.
let applied: ThemeTokens | null = null;
const listeners = new Set<() => void>();

export function refreshThemeTokens() {
  applied = readThemeTokens();
  listeners.forEach((listener) => listener());
}

export function subscribeThemeTokens(listener: () => void) {
  listeners.add(listener);
  return () => {
    listeners.delete(listener);
  };
}

export function appliedThemeTokens(): ThemeTokens {
  return (applied ??= readThemeTokens());
}

// The tokens as antd's: only those the style sheet has. A key that is
// present but undefined would replace antd's default with nothing (an
// undefined colorError comes out black), so a missing token gets no key.
export function antdTokenOverrides(tokens: ThemeTokens) {
  const overrides = {
    colorSuccess: tokens.success,
    colorWarning: tokens.warning,
    colorError: tokens.danger,
    colorInfo: tokens.info,
    colorTextDescription: tokens.fgMuted,
    borderRadius: tokens.radiusControl,
    borderRadiusLG: tokens.radiusPanel
  };
  return Object.fromEntries(
    Object.entries(overrides).filter(([, value]) => value !== undefined)
  ) as { [K in keyof typeof overrides]?: NonNullable<(typeof overrides)[K]> };
}
