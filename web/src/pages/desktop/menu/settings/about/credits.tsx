import { useState } from 'react';
import { Button, Modal } from 'antd';
import clsx from 'clsx';
import { ClapperboardIcon, HeartIcon, LanguagesIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';

import { dialogWidth } from '@/components/ui/dialog.ts';

export const Credits = () => {
  const { t } = useTranslation();
  const tr = (key: string) => t(`settings.about.credits.${key}`);
  const [open, setOpen] = useState(false);
  const [paused, setPaused] = useState(false);

  const entries = [
    { name: 'dormancygrace', contribution: tr('projectLead') },
    {
      name: 'possiblyneal',
      contribution: tr('possiblyneal'),
      url: 'https://github.com/possiblyneal'
    },
    {
      name: 'Lady-Galadriel',
      contribution: tr('ladyGaladriel'),
      url: 'https://github.com/Lady-Galadriel'
    },
    {
      name: 'KWottrich',
      contribution: 'GitHub Sponsors',
      url: 'https://github.com/KWottrich'
    },
    {
      name: 'WiesiDeluxe',
      contribution: 'GitHub Sponsors · NanoKVM Pro Desk',
      url: 'https://github.com/WiesiDeluxe'
    },
    {
      name: 'DaLiV',
      contribution: 'NanoKVM Lite · #1647 · #1686 · #1688',
      url: 'https://github.com/dormancygrace/NanoKVM-OS/issues?q=is%3Aissue+author%3ADaLiV'
    },
    {
      name: 'Msprg',
      contribution: tr('msprg'),
      url: 'https://github.com/Msprg'
    },
    {
      name: 'neVERberleRfellerER',
      contribution: tr('neverberlerfellerer'),
      url: 'https://github.com/neVERberleRfellerER'
    },
    { name: 'wenjie', contribution: tr('wenjie') },
    { name: 'Z2Z-GuGu', contribution: tr('z2zGuGu') },
    { name: 'Alexander-Ger-Reich', contribution: tr('alexanderGerReich') },
    { name: 'AndrewMoryakov', contribution: tr('andrewMoryakov') },
    { name: 'watermeko', contribution: tr('watermeko') },
    { name: 'scpcom', contribution: tr('scpcom') },
    { name: 'LingkongSky', contribution: tr('lingkongSky') },
    { name: 'polyzium', contribution: tr('polyzium') },
    { name: 'Yury Pekishev', contribution: tr('yuryPekishev') },
    { name: 'Thomas Pressnell', contribution: tr('thomasPressnell') },
    { name: 'S33G', contribution: tr('s33g') },
    { name: 'gxcreator (Nikita S.)', contribution: tr('gxcreator') },
    { name: 'rockymtngeek', contribution: tr('rockymtngeek') },
    { name: 'yuzi-co / IronKVM', contribution: tr('yuziCo') },
    { name: 'Sipeed NanoKVM', contribution: tr('sipeed') },
    { name: 'SOPHGO / CVITEK', contribution: tr('silicon') },
    {
      name: 'Linux · U-Boot · OpenSBI · Buildroot · Alpine Linux · APK Tools · OpenRC',
      contribution: tr('systemStack')
    },
    {
      name: 'React · Ant Design · libwebsockets · libdatachannel · OpenSSL · Opus · live555 · Mediabunny · RustDesk · Transmission',
      contribution: tr('appStack'),
      url: 'https://dormancygrace.github.io/NanoKVM-OS/docs/THIRD-PARTY.html'
    },
    { name: 'Milk-V · Radxa · PiKVM', contribution: tr('projects') },
    {
      name: 'open-nanokvm-pro',
      contribution: 'NanoKVM Pro (AX630C)',
      url: 'https://github.com/GoogleBot42/open-nanokvm-pro'
    },
    {
      name: 'iPXE · netboot.xyz',
      contribution: t('image.netboot.tab'),
      url: 'https://dormancygrace.github.io/NanoKVM-OS/docs/NETBOOT.html'
    },
    {
      name: tr('contributorsTitle'),
      contribution: tr('contributors'),
      url: 'https://github.com/dormancygrace/NanoKVM-OS/graphs/contributors'
    }
  ];

  const translators = [
    { name: 'Pavel Borecki', language: 'Česky', url: 'https://github.com/p-bo' },
    {
      name: 'Alexander-Ger-Reich',
      language: 'Deutsch · English',
      url: 'https://github.com/Alexander-Ger-Reich'
    },
    { name: 'polyzium', language: 'Русский', url: 'https://github.com/polyzium' },
    {
      name: 'Daniel Nylander',
      language: 'Svenska',
      url: 'https://hosted.weblate.org/user/yeagersthlm2/'
    },
    {
      name: 'György Tamás Vizi',
      language: 'Magyar',
      url: 'https://hosted.weblate.org/user/wise0tamas/'
    }
  ];

  function show() {
    setPaused(false);
    setOpen(true);
  }

  return (
    <>
      <Button type="primary" icon={<ClapperboardIcon size={16} />} onClick={show}>
        {tr('button')}
      </Button>
      <Modal
        open={open}
        centered
        width={dialogWidth.large}
        title={tr('title')}
        destroyOnHidden
        onCancel={() => setOpen(false)}
        footer={
          // Two buttons of one size: equal columns, and no shadow, which made
          // the filled one look taller than the outlined one. The first holds
          // both of its labels, so that it does not change width with them.
          <div className="flex justify-end">
            <div className="grid auto-cols-fr grid-flow-col gap-2">
              <Button className="min-w-24 shadow-none" onClick={() => setPaused((value) => !value)}>
                <span className="grid">
                  {[tr('pause'), tr('resume')].map((label, index) => (
                    <span
                      key={label}
                      className={clsx(
                        'col-start-1 row-start-1',
                        (index === 1) !== paused && 'invisible'
                      )}
                    >
                      {label}
                    </span>
                  ))}
                </span>
              </Button>
              <Button
                type="primary"
                className="min-w-24 shadow-none"
                onClick={() => setOpen(false)}
              >
                {tr('close')}
              </Button>
            </div>
          </div>
        }
      >
        <div className="nanokvm-credits-viewport">
          <div
            className={clsx('nanokvm-credits-roll', paused && 'is-paused')}
            onAnimationEnd={(event) => {
              if (event.animationName === 'nanokvm-credits-roll') setOpen(false);
            }}
          >
            <img
              src="/nanokvm-os-connection.svg?v=3"
              alt="NanoKVM OS"
              className="mx-auto block size-20"
            />
            <h2 className="text-fg mt-5 text-center text-2xl font-semibold">NanoKVM OS</h2>
            <p className="text-fg-muted mt-2 text-center text-sm">{tr('madePossibleBy')}</p>

            <section className="border-line mt-12 rounded-xl border p-5 text-center">
              <HeartIcon aria-hidden="true" size={28} className="mx-auto text-[#f43f5e]" />
              <h3 className="text-fg mt-3 text-lg font-semibold">{tr('hardwareSupportTitle')}</h3>
              <a
                href="https://github.com/p-bo"
                target="_blank"
                rel="noopener noreferrer"
                className="text-info rounded-control mt-4 inline-block font-medium underline-offset-4 hover:underline focus-visible:outline focus-visible:outline-2"
              >
                Pavel Borecki
              </a>
              <p className="text-fg-muted mt-2 text-sm leading-relaxed">
                {tr('pavelHardwareThanks')}
              </p>
            </section>

            <section className="border-line mt-12 rounded-xl border p-5 text-center">
              <LanguagesIcon aria-hidden="true" size={28} className="text-info mx-auto" />
              <h3 className="text-fg mt-3 text-lg font-semibold">{tr('translationTitle')}</h3>
              <p className="text-fg-muted mt-2 text-sm leading-relaxed">
                {tr('translationThanks')}
              </p>
              <ul className="mt-6 list-none space-y-4 p-0">
                {translators.map((person) => (
                  <li key={person.url}>
                    <a
                      href={person.url}
                      target="_blank"
                      rel="noopener noreferrer"
                      className="text-info rounded-control underline-offset-4 hover:underline focus-visible:outline focus-visible:outline-2"
                    >
                      {person.name}
                    </a>
                    <p className="text-fg-muted mt-1 text-sm">{person.language}</p>
                  </li>
                ))}
              </ul>
              <div className="border-line mt-6 border-t pt-5">
                <a
                  href="https://hosted.weblate.org/engage/nanokvm-os/"
                  target="_blank"
                  rel="noopener noreferrer"
                  className="text-info rounded-control font-medium underline-offset-4 hover:underline focus-visible:outline focus-visible:outline-2"
                >
                  Hosted Weblate
                </a>
                <p className="text-fg-muted mt-2 text-sm leading-relaxed">
                  {tr('translationPlatform')}
                </p>
              </div>
            </section>

            <div className="mt-14 space-y-12">
              {entries.map((entry) => (
                <section key={entry.name} className="space-y-2 text-center">
                  <h3 className="text-fg mx-auto max-w-md text-lg font-medium">
                    {entry.url ? (
                      <a
                        href={entry.url}
                        target="_blank"
                        rel="noopener noreferrer"
                        className="text-info rounded-control underline-offset-4 hover:underline focus-visible:outline focus-visible:outline-2"
                      >
                        {entry.name}
                      </a>
                    ) : (
                      entry.name
                    )}
                  </h3>
                  <p className="text-fg-muted mx-auto max-w-md text-sm leading-relaxed">
                    {entry.contribution}
                  </p>
                </section>
              ))}
            </div>

            <p className="text-fg mt-16 text-center text-base font-medium">{tr('closing')}</p>
          </div>
        </div>
      </Modal>
    </>
  );
};
