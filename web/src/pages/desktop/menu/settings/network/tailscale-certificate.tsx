import { useCallback, useEffect, useState } from 'react';
import { Alert, Button, message } from 'antd';
import { useSetAtom } from 'jotai';
import { RefreshCwIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';

import * as api from '@/api/extensions/tailscale.ts';
import { showRequestError } from '@/lib/show-request-error.ts';
import { settingsRequestAtom } from '@/jotai/settings.ts';
import { confirmAction } from '@/components/ui/confirm.ts';
import { Panel, PanelTitle, StatusBadge } from '@/components/ui/settings.tsx';

const POLL_MS = 2000;
// MagicDNS and HTTPS certificates are switched on there, for the whole tailnet.
const ADMIN_CONSOLE = 'https://login.tailscale.com/admin/dns';

/*
 * The certificate for the device's Tailscale name, beside the one above:
 * HTTPS presents it for that name only. The server gets it from Tailscale on
 * request, in the background, and renews it by itself. Hidden while
 * Tailscale is not installed.
 */
export const TailscaleCertificate = ({ https }: { https: boolean }) => {
  const { t, i18n } = useTranslation();
  const openSettings = useSetAtom(settingsRequestAtom);
  const [status, setStatus] = useState<api.TailscaleCertificate>();
  const [busy, setBusy] = useState(false);

  const load = useCallback(async () => {
    try {
      const rsp = await api.getCertificate();
      if (rsp.code === 0) setStatus(rsp.data);
    } catch {
      /* the last known state stays */
    }
  }, []);

  useEffect(() => {
    void load();
  }, [load]);

  useEffect(() => {
    if (!status?.running) return;
    const timer = setInterval(() => void load(), POLL_MS);
    return () => clearInterval(timer);
  }, [status?.running, load]);

  if (!status || (status.state === 'notInstall' && !status.stored)) return null;

  const { certificate, domain, running, stored } = status;
  const name = certificate?.dnsNames[0] ?? domain;
  // There is a certificate to go on with when a renewal fails.
  const usable = !!certificate && !certificate.expired;

  async function run(action: typeof api.issueCertificate, done?: string) {
    setBusy(true);
    try {
      const rsp = await action();
      if (rsp.code !== 0) {
        showRequestError(rsp, 'settings.network.tailscaleCertificate.failed');
        // What the page showed was out of date.
        await load();
        return;
      }
      setStatus(rsp.data);
      if (done) message.success(t(done));
    } catch (error) {
      showRequestError(error, 'settings.network.tailscaleCertificate.failed');
    } finally {
      setBusy(false);
    }
  }

  async function issue() {
    const ok = await confirmAction({
      title: t('settings.network.tailscaleCertificate.getTitle'),
      content: t('settings.network.tailscaleCertificate.getConfirm', { domain }),
      okText: t('settings.network.tailscaleCertificate.get')
    });
    if (ok) await run(api.issueCertificate);
  }

  async function remove() {
    const ok = await confirmAction({
      title: t('settings.network.tailscaleCertificate.removeTitle'),
      content: t('settings.network.tailscaleCertificate.removeConfirm'),
      okText: t('settings.network.tailscaleCertificate.remove'),
      danger: true
    });
    if (ok) await run(api.removeCertificate, 'settings.network.tailscaleCertificate.removed');
  }

  return (
    <Panel className="space-y-3">
      <div className="flex flex-wrap items-center justify-between gap-3">
        <PanelTitle>{t('settings.network.tailscaleCertificate.title')}</PanelTitle>
        {certificate && (
          <StatusBadge tone={certificate.expired ? 'danger' : https ? 'success' : 'neutral'}>
            {t(
              certificate.expired
                ? 'settings.network.tls.certificate.expired'
                : 'settings.network.tailscaleCertificate.validUntil',
              {
                date: new Date(certificate.notAfter).toLocaleDateString(i18n.language, {
                  dateStyle: 'medium'
                })
              }
            )}
          </StatusBadge>
        )}
      </div>
      <p className="text-fg-muted m-0 text-xs">
        {t('settings.network.tailscaleCertificate.description')}
      </p>
      {name && <p className="text-fg m-0 text-sm break-all">{name}</p>}
      {stored && !https && (
        <p className="text-fg-muted m-0 text-xs">{t('settings.network.tls.certificate.offNote')}</p>
      )}

      {status.state !== 'running' && (
        <Alert
          type="info"
          showIcon
          message={t('settings.network.tailscaleCertificate.notConnected')}
          action={
            <Button size="small" onClick={() => openSettings('vpn-tailscale')}>
              {t('settings.network.tailscaleCertificate.openTailscale')}
            </Button>
          }
        />
      )}
      {status.state === 'running' && !domain && (
        <Alert
          type="info"
          showIcon
          message={
            <>
              <p className="m-0">{t('settings.network.tailscaleCertificate.turnedOff')}</p>
              <a href={ADMIN_CONSOLE} target="_blank" rel="noreferrer">
                {t('settings.network.tailscaleCertificate.openConsole')}
              </a>
            </>
          }
          action={
            <Button size="small" icon={<RefreshCwIcon size={14} />} onClick={() => void load()}>
              {t('settings.network.tailscaleCertificate.checkAgain')}
            </Button>
          }
        />
      )}
      {status.error && !running && (
        <Alert
          type={usable ? 'warning' : 'error'}
          showIcon
          message={
            <>
              <p className="m-0">
                {t(
                  usable
                    ? 'settings.network.tailscaleCertificate.renewFailed'
                    : 'settings.network.tailscaleCertificate.failed'
                )}
              </p>
              <p className="text-fg-muted m-0 text-xs break-words">{status.error}</p>
            </>
          }
        />
      )}

      <div className="flex flex-wrap items-center gap-3">
        <Button
          type={stored ? 'default' : 'primary'}
          loading={busy || running}
          disabled={!domain}
          onClick={() => void (stored ? run(api.issueCertificate) : issue())}
        >
          {t(
            stored
              ? 'settings.network.tailscaleCertificate.renew'
              : 'settings.network.tailscaleCertificate.get'
          )}
        </Button>
        {stored && (
          <Button danger disabled={busy} onClick={() => void remove()}>
            {t('settings.network.tailscaleCertificate.remove')}
          </Button>
        )}
        {running && (
          <span className="text-fg-muted text-xs">
            {t('settings.network.tailscaleCertificate.running')}
          </span>
        )}
      </div>
    </Panel>
  );
};
