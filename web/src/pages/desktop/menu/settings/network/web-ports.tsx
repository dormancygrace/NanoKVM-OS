import { useEffect, useState } from 'react';
import { Button, InputNumber, message } from 'antd';
import { useTranslation } from 'react-i18next';

import * as api from '@/api/vm.ts';
import { showRequestError } from '@/lib/show-request-error.ts';
import { probeWebPort, reopenWebAddress, webAddress } from '@/lib/web-ports.ts';
import { SettingRow } from '@/components/ui/settings.tsx';

export function WebPorts({ disabled }: { disabled: boolean }) {
  const { t } = useTranslation();
  const [saved, setSaved] = useState<api.WebPorts & { tls: boolean }>();
  const [http, setHttp] = useState<number | null>(null);
  const [https, setHttps] = useState<number | null>(null);
  const [busy, setBusy] = useState(false);
  const [error, setError] = useState('');

  useEffect(() => {
    void api.getWebPorts().then(
      (rsp) => {
        if (rsp.code === 0) {
          setSaved(rsp.data);
          setHttp(rsp.data.http);
          setHttps(rsp.data.https);
        } else {
          setError(rsp.msg);
        }
      },
      () => setError(t('managementPorts.loadFailed'))
    );
  }, [t]);

  async function save() {
    if (!saved || http === null || https === null || http === https) return;
    setBusy(true);
    try {
      let rsp = await api.setWebPorts({ http, https });
      if (rsp.code !== 0) return showRequestError(rsp);
      let target = new URL(window.location.href);
      if (rsp.data?.challenge && rsp.data.port) {
        target = webAddress(saved.tls, rsp.data.port);
        const proof = await probeWebPort(target, rsp.data.challenge);
        if (!proof) {
          void message.error(t('managementPorts.unreachable'));
          return;
        }
        rsp = await api.confirmWebPorts(proof);
        if (rsp.code !== 0) return showRequestError(rsp);
      }
      if (rsp.data?.restart) {
        await reopenWebAddress(target);
      }
    } catch (err) {
      showRequestError(err);
    } finally {
      setBusy(false);
    }
  }

  const unavailable = disabled || busy || !saved;
  const unchanged = saved?.http === http && saved?.https === https;
  const duplicate = http !== null && http === https;
  return (
    <>
      <SettingRow
        label={t('managementPorts.http')}
        htmlFor="web-http-port"
        description={error || undefined}
      >
        <InputNumber
          id="web-http-port"
          min={1}
          max={65535}
          precision={0}
          value={http}
          disabled={unavailable}
          onChange={setHttp}
        />
      </SettingRow>
      <SettingRow label={t('managementPorts.https')} htmlFor="web-https-port">
        <InputNumber
          id="web-https-port"
          min={1}
          max={65535}
          precision={0}
          value={https}
          disabled={unavailable}
          onChange={setHttps}
        />
      </SettingRow>
      <div className="mb-4 flex items-center justify-end gap-3">
        {duplicate && (
          <span role="alert" className="text-fg-muted text-xs">
            {t('managementPorts.distinct')}
          </span>
        )}
        {busy && (
          <span role="status" className="text-fg-muted text-xs">
            {t('managementPorts.checking')}
          </span>
        )}
        <Button
          disabled={unavailable || http === null || https === null || duplicate || unchanged}
          loading={busy}
          onClick={save}
        >
          {t('managementPorts.apply')}
        </Button>
      </div>
    </>
  );
}
