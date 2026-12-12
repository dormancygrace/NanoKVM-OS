import { useEffect, useState } from 'react';
import { useAuth } from '@/contexts/auth.ts';
import { ExternalLinkIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';

import { getRustDeskStatus } from '@/api/rustdesk';
import { Panel, SettingsSection } from '@/components/ui/settings.tsx';

const repository = 'https://github.com/dormancygrace/NanoKVM-OS';
const notices = `${repository}/blob/main/docs/THIRD-PARTY.md`;

type Component = { name: string; license: string; source: string };

// What docs/THIRD-PARTY.md names, by where it runs. The licence texts and the
// complete list come with the image and the repository; this page is the way
// to them from the device.
const system: Component[] = [
  { name: 'NanoKVM OS', license: 'GPL-3.0', source: repository },
  { name: 'Linux', license: 'GPL-2.0', source: `${repository}/tree/main/platform` },
  {
    name: 'Alpine Linux',
    license: 'MIT, GPL-2.0, …',
    source: 'https://gitlab.alpinelinux.org/alpine/aports'
  }
];

const server: Component[] = [
  { name: 'libwebsockets', license: 'MIT', source: 'https://github.com/warmcat/libwebsockets' },
  { name: 'glaze', license: 'MIT', source: 'https://github.com/stephenberry/glaze' },
  { name: 'rapidyaml', license: 'MIT', source: 'https://github.com/biojppm/rapidyaml' },
  {
    name: 'libdatachannel',
    license: 'MPL-2.0',
    source: 'https://github.com/paullouisageneau/libdatachannel'
  },
  { name: 'libjuice', license: 'MPL-2.0', source: 'https://github.com/paullouisageneau/libjuice' },
  { name: 'libsrtp', license: 'BSD-3-Clause', source: 'https://github.com/cisco/libsrtp' },
  {
    name: 'usrsctp',
    license: 'BSD-3-Clause',
    source: 'https://github.com/paullouisageneau/usrsctp'
  },
  { name: 'plog', license: 'MIT', source: 'https://github.com/SergiusTheBest/plog' },
  {
    name: 'libjpeg-turbo',
    license: 'IJG, BSD-3-Clause, zlib',
    source: 'https://github.com/libjpeg-turbo/libjpeg-turbo'
  },
  { name: 'libspng', license: 'BSD-2-Clause', source: 'https://github.com/randy408/libspng' },
  { name: 'live555', license: 'LGPL-3.0-or-later', source: 'http://www.live555.com/liveMedia/' },
  { name: 'curl', license: 'curl', source: 'https://curl.se/' },
  {
    name: 'libtransmission',
    license: 'GPL-2.0 / GPL-3.0',
    source: 'https://github.com/transmission/transmission'
  },
  {
    name: 'multipart-parser-c',
    license: 'MIT',
    source: 'https://github.com/iafonov/multipart-parser-c'
  },
  { name: 'libopus', license: 'BSD-3-Clause', source: 'https://opus-codec.org/' }
];

const web: Component[] = [
  { name: 'React', license: 'MIT', source: 'https://github.com/facebook/react' },
  { name: 'Ant Design', license: 'MIT', source: 'https://github.com/ant-design/ant-design' },
  { name: 'Mediabunny', license: 'MPL-2.0', source: 'https://github.com/Vanilagy/mediabunny' },
  { name: 'Inter', license: 'OFL-1.1', source: 'https://github.com/rsms/inter' }
];

const rustDeskSource = `${repository}/tree/main/addons/rustdesk`;

const List = ({ title, items }: { title: string; items: Component[] }) => {
  const { t } = useTranslation();
  return (
    <SettingsSection title={title}>
      <Panel className="p-0!">
        <ul className="m-0 list-none p-0">
          {items.map((item) => (
            <li
              key={item.name}
              className="border-line flex items-center gap-3 border-t px-4 py-2.5 text-sm first:border-t-0"
            >
              <span className="text-fg min-w-0 flex-1 truncate">{item.name}</span>
              <span className="text-fg-muted shrink-0 text-xs">{item.license}</span>
              <a
                href={item.source}
                target="_blank"
                rel="noopener noreferrer"
                aria-label={`${item.name}: ${t('settings.about.licenses.source')}`}
                className="text-info! hover:text-info/80! inline-flex shrink-0 items-center gap-1 text-xs"
              >
                {t('settings.about.licenses.source')}
                <ExternalLinkIcon size={12} aria-hidden="true" />
              </a>
            </li>
          ))}
        </ul>
      </Panel>
    </SettingsSection>
  );
};

// Settings > About > Open-source licenses: the components of the system with
// their licences and where their source is. The RustDesk add-on is under the
// AGPL: its line leads to the source of the version this device runs, as the
// device itself names it.
export const Licenses = () => {
  const { t } = useTranslation('translation', { keyPrefix: 'settings.about.licenses' });
  const { account } = useAuth();
  const admin = account.role === 'admin';
  const [rustDesk, setRustDesk] = useState(rustDeskSource);

  useEffect(() => {
    if (!admin) return;
    const controller = new AbortController();
    getRustDeskStatus(controller.signal)
      .then((rsp) => {
        if (rsp.code === 0 && rsp.data?.source_url) setRustDesk(rsp.data.source_url);
      })
      .catch(() => undefined);
    return () => controller.abort();
  }, [admin]);

  const addons: Component[] = [
    { name: 'RustDesk (nanokvm-rustdesk)', license: 'AGPL-3.0-only', source: rustDesk },
    {
      name: 'ZeroTier',
      license: 'MPL-2.0',
      source: 'https://github.com/zerotier/ZeroTierOne'
    },
    {
      name: 'ZeroClaw',
      license: 'Apache-2.0 / MIT',
      source: 'https://github.com/zeroclaw-labs/zeroclaw'
    },
    {
      name: 'LibreHardwareMonitor',
      license: 'MPL-2.0',
      source: 'https://github.com/LibreHardwareMonitor/LibreHardwareMonitor'
    }
  ];

  return (
    <div className="space-y-6">
      <p className="text-fg-muted m-0 text-sm">{t('description')}</p>
      <List title={t('system')} items={system} />
      <List title={t('server')} items={server} />
      <List title={t('web')} items={web} />
      <List title={t('addons')} items={addons} />
      <p className="text-fg-muted m-0 text-sm">
        {t('full')}{' '}
        <a
          href={notices}
          target="_blank"
          rel="noopener noreferrer"
          className="text-info! hover:text-info/80!"
        >
          docs/THIRD-PARTY.md
        </a>
      </p>
    </div>
  );
};
