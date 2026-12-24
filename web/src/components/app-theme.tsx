import {
  PropsWithChildren,
  ReactNode,
  useEffect,
  useLayoutEffect,
  useMemo,
  useSyncExternalStore
} from 'react';
import { StyleProvider } from '@ant-design/cssinjs';
import { theme as antdTheme, ConfigProvider } from 'antd';
import { useAtomValue } from 'jotai';
import { useTranslation } from 'react-i18next';

import { antdTokenOverrides, appliedThemeTokens, subscribeThemeTokens } from '@/lib/theme-tokens';
import { applyTheme } from '@/lib/theme.ts';
import {
  brandingAtom,
  brandingButtonColor,
  buttonTextColor,
  colorOnDark,
  colorOnLight
} from '@/jotai/branding';
import { themeAtom } from '@/jotai/settings.ts';

// The page behind a dialog is dimmed, never blurred: a blur costs the
// browser most where the video is.
const overlay = { mask: { blur: false } };
// Ant Design writes the buttons of a question itself, in English.
const okText = 'OK';

export const AppTheme = ({ children }: PropsWithChildren) => {
  const branding = useAtomValue(brandingAtom);
  const theme = useAtomValue(themeAtom);
  const buttonColor = brandingButtonColor(branding);
  const colorPrimary = theme === 'light' ? colorOnLight(buttonColor) : buttonColor;
  // The style sheet's tokens, sampled when the theme was applied to the root
  // element: at start (main.tsx) and in the layout effect below, so the page
  // and antd change together, before the browser paints.
  const tokens = useSyncExternalStore(subscribeThemeTokens, appliedThemeTokens);
  const themeConfig = useMemo(() => {
    return {
      algorithm: theme === 'light' ? antdTheme.defaultAlgorithm : antdTheme.darkAlgorithm,
      token: {
        fontFamily: 'var(--font-sans)',
        colorPrimary,
        ...antdTokenOverrides(tokens)
      },
      components: {
        Button: {
          primaryColor: buttonTextColor(colorPrimary)
        },
        Collapse: {
          headerPadding: 0,
          contentPadding: 0
        }
      }
    };
  }, [colorPrimary, theme, tokens]);

  const { t, i18n } = useTranslation();
  const cancelText = t('auth.cancel');
  const locale = useMemo(
    () => ({
      locale: i18n.language,
      Modal: { okText, cancelText, justOkText: okText },
      Popconfirm: { okText, cancelText }
    }),
    [cancelText, i18n.language]
  );

  // The Tailwind colours follow the attribute on the root element.
  useLayoutEffect(() => applyTheme(theme), [theme]);

  // The accent for plain CSS, where it is text and marks on the theme's
  // surfaces: legible on them whatever colour was chosen.
  const accent = theme === 'light' ? colorPrimary : colorOnDark(buttonColor);
  useLayoutEffect(() => {
    document.documentElement.style.setProperty('--color-accent', accent);
  }, [accent]);

  // Ant Design mounts static dialogs and messages in separate React roots.
  useEffect(() => {
    ConfigProvider.config({
      holderRender: (node: ReactNode) => (
        <StyleProvider layer>
          <ConfigProvider theme={themeConfig} locale={locale} modal={overlay} drawer={overlay}>
            {node}
          </ConfigProvider>
        </StyleProvider>
      )
    });
  }, [themeConfig, locale]);

  return (
    <ConfigProvider theme={themeConfig} locale={locale} modal={overlay} drawer={overlay}>
      {children}
    </ConfigProvider>
  );
};
