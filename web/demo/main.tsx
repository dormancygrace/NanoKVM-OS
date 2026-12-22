import { StyleProvider } from '@ant-design/cssinjs';
import i18n from 'i18next';
import { getDefaultStore, useAtom, useAtomValue } from 'jotai';
import { LayoutDashboard, Maximize, Monitor, Thermometer } from 'lucide-react';
import { createRoot } from 'react-dom/client';
import { initReactI18next } from 'react-i18next';
import { HashRouter, Link, NavLink, useLocation } from 'react-router-dom';

import en from '@/i18n/locales/en.json';
import { sensorValue } from '@/lib/host-sensors.ts';
import { themeSettingAtom } from '@/jotai/settings.ts';
import { AppTheme } from '@/components/app-theme.tsx';
import { ThemeToggle } from '@/components/theme-toggle.tsx';
import { Panel } from '@/components/ui/settings.tsx';
import { HostSensorsCard } from '@/pages/overview/host-sensors-card.tsx';
import { HostCard } from '@/pages/overview/host.tsx';
import { KvmSwitchCard } from '@/pages/overview/kvm-card.tsx';

import logo from '../public/nanokvm-os-connection.svg';
import { computerAtom, pinsAtom, useHostSensors } from './device';
import { Display } from './display';

import '@fontsource-variable/inter';
import './style.css';

export function Demo() {
  const { pathname } = useLocation();
  const { host } = useAtomValue(computerAtom);
  const screen = pathname === '/screen';
  const sensors = pathname === '/sensors';
  return (
    <main className="text-fg mx-auto max-w-[1180px] p-4 md:p-8">
      <header className="border-line flex flex-wrap items-center gap-3 border-b pb-5">
        <img src={logo} width="34" alt="" />
        <strong className="text-fg-strong text-xl">NanoKVM OS</strong>
        <span className="text-accent bg-accent/10 rounded-full px-3 py-1 text-xs font-medium">
          Live Demo
        </span>
        <div className="ml-auto">
          <ThemeToggle />
        </div>
      </header>
      <nav className="my-5 flex flex-wrap gap-2">
        {(
          [
            ['/', LayoutDashboard, 'Overview'],
            ['/screen', Monitor, 'Console'],
            ['/sensors', Thermometer, 'Sensors']
          ] as const
        ).map(([to, Icon, label]) => (
          <NavLink
            key={to}
            to={to}
            className="text-fg hover:bg-tint/10 aria-[current=page]:bg-surface-raised flex items-center gap-2 rounded-lg px-3 py-2 font-medium no-underline"
          >
            <Icon size={17} />
            {label}
          </NavLink>
        ))}
      </nav>
      <div
        className={
          screen ? 'grid gap-4 lg:grid-cols-[1fr_290px]' : 'grid gap-4 md:grid-cols-[40%_1fr]'
        }
      >
        <div className="flex min-w-0 flex-col gap-4">
          {sensors ? (
            <HostCard />
          ) : (
            <Link
              to={screen ? '/' : '/screen'}
              className="border-line bg-surface text-fg rounded-panel block overflow-hidden border no-underline"
            >
              <Display />
              <div className="flex items-center gap-2 px-4 py-3">
                <span className="bg-success size-2 rounded-full" />
                {host} · HDMI · 1080p60
                <span className="text-fg-muted ml-auto flex items-center gap-2">
                  {screen ? (
                    'Overview'
                  ) : (
                    <>
                      <Maximize size={16} />
                      Open console
                    </>
                  )}
                </span>
              </div>
            </Link>
          )}
          {!screen && <KvmSwitchCard locked={false} />}
        </div>
        <div className="flex min-w-0 flex-col gap-4">
          {screen ? (
            <KvmSwitchCard locked={false} />
          ) : (
            <>
              {!sensors && <HostCard />}
              <HostSensorsCard locked={false} admin={false} />
              {sensors && <SensorPicker />}
            </>
          )}
        </div>
      </div>
      <p className="text-fg-muted mt-5 text-center text-xs">
        Simulated hardware · Select a computer to switch the console. No device connected.
      </p>
    </main>
  );
}

await i18n.use(initReactI18next).init({
  lng: 'en',
  resources: { en: { translation: en } },
  interpolation: { escapeValue: false }
});
getDefaultStore().set(themeSettingAtom, 'dark');
createRoot(document.getElementById('root')!).render(
  <StyleProvider layer>
    <AppTheme>
      <HashRouter>
        <Demo />
      </HashRouter>
    </AppTheme>
  </StyleProvider>
);

function SensorPicker() {
  const [pins, setPins] = useAtom(pinsAtom);
  const { state } = useHostSensors();
  return (
    <Panel>
      <strong>Show on Overview</strong>
      {state.status.report?.sensors.map((sensor, i) => {
        const pinned = pins.includes(i);
        return (
          <label
            key={sensor.name}
            className="border-line flex cursor-pointer items-center gap-3 border-b py-2 last:border-0"
          >
            <input
              type="checkbox"
              className="accent-accent"
              checked={pinned}
              disabled={pinned && pins.length === 1}
              onChange={() => setPins(pinned ? pins.filter((n) => n !== i) : [...pins, i])}
            />
            {sensor.name}
            <span className="text-fg-muted ml-auto">{sensorValue(sensor)}</span>
          </label>
        );
      })}
    </Panel>
  );
}
