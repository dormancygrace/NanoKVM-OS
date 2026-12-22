import { i18nReady } from '@/i18n';
import { router } from '@/router';
import { StyleProvider } from '@ant-design/cssinjs';
import i18n from 'i18next';
import { getDefaultStore } from 'jotai';
import { createRoot } from 'react-dom/client';
import { RouterProvider } from 'react-router-dom';

import { client } from '@/lib/websocket';
import { terminalEngineAtom } from '@/jotai/graphics';
import { themeSettingAtom } from '@/jotai/settings';
import { AppTheme } from '@/components/app-theme.tsx';
import { RecheckDialog } from '@/components/recheck-dialog';

import '@fontsource-variable/inter';
import './style.css';

// Keep the real UI, including ProtectedRoute and the normal login form.
// There is no input server. Never start the reconnect loop or send HID.
client.connect = () => {};
client.send = () => false;
Object.assign(client, { getConnectionStatus: () => 'connected', getControlEnabled: () => true });
getDefaultStore().set(terminalEngineAtom, 'xterm');
await i18nReady;
if (document.documentElement.hasAttribute('data-record')) await i18n.changeLanguage('en');
getDefaultStore().set(themeSettingAtom, 'dark');
createRoot(document.getElementById('root')!).render(
  <StyleProvider layer>
    <AppTheme>
      <div className="demo-notice">
        <strong>Live Demo</strong> · admin / admin · Simulated hardware <a href="./">Reset</a>
      </div>
      <RouterProvider router={router} />
      <RecheckDialog />
    </AppTheme>
  </StyleProvider>
);
