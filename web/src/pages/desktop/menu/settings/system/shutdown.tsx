import { useState } from 'react';
import { Button, Checkbox } from 'antd';
import { useTranslation } from 'react-i18next';

import * as vmApi from '@/api/vm.ts';
import { http } from '@/lib/http';
import { showRequestError } from '@/lib/show-request-error';
import { confirmAction } from '@/components/ui/confirm';
import { Panel, SettingRow, SettingsSection } from '@/components/ui/settings';

// The power of the device itself: restart it, or stop it so that its power
// can be taken away. The computer's power is Computer > Power.
export const DevicePower = () => {
  const { t } = useTranslation();
  const [magicWake, setMagicWake] = useState(false);
  const [busy, setBusy] = useState(false);
  const [restarting, setRestarting] = useState(false);
  const title = t('settings.shutdown.title');
  const explanation = t('settings.shutdown.description');

  async function reboot() {
    if (busy || restarting) return;
    if (
      !(await confirmAction({
        title: t('settings.device.rebootDesc'),
        okText: t('settings.device.reboot'),
        cancelText: t('settings.device.cancelBtn'),
        danger: true,
        safeDefault: true
      }))
    )
      return;
    setRestarting(true);
    // The page comes back by itself once the device is up again.
    const reload = setTimeout(() => window.location.reload(), 30000);
    try {
      const rsp = await vmApi.reboot();
      if (rsp.code !== 0) {
        showRequestError(rsp);
        clearTimeout(reload);
        setRestarting(false);
      }
    } catch (err) {
      showRequestError(err);
      clearTimeout(reload);
      setRestarting(false);
    }
  }

  async function shutdown() {
    if (busy) return;
    if (
      !(await confirmAction({
        title,
        content: explanation,
        okText: title,
        cancelText: t('settings.device.cancelBtn'),
        danger: true,
        safeDefault: true
      }))
    )
      return;
    setBusy(true);
    let token: string | undefined;
    let commitRejected = false;
    try {
      const prepared = await http.post<{ token: string }>(
        '/api/vm/system/shutdown',
        { action: 'prepare', magicWake },
        { sensitive: true }
      );
      if (prepared.code !== 0) throw new Error(prepared.msg);
      token = prepared.data.token;
      // Persist the recovery capability before authorizing any service stop.
      sessionStorage.setItem('nanokvm-standby-key', token);
      if (sessionStorage.getItem('nanokvm-standby-key') !== token)
        throw new Error('The browser could not save the restart key.');
      const committed = await http.post(
        '/api/vm/system/shutdown',
        { action: 'commit', token },
        { sensitive: true }
      );
      if (committed.code !== 0) {
        commitRejected = true;
        throw new Error(committed.msg);
      }
      window.location.assign('/standby');
    } catch (error) {
      if (token && !commitRejected) {
        // The commit reply may have been lost as services stopped. Preserve
        // the key and open the status page; never infer success from a timeout.
        try {
          const cancelled = await http.post(
            '/api/vm/system/shutdown',
            { action: 'cancel', token },
            { sensitive: true }
          );
          if (cancelled.code !== 0) {
            window.location.assign('/standby');
            return;
          }
        } catch {
          window.location.assign('/standby');
          return;
        }
      }
      showRequestError(error);
      setBusy(false);
    }
  }

  return (
    <SettingsSection title={t('settings.device.power.title')}>
      <Panel className="space-y-4">
        <SettingRow
          label={t('settings.device.power.restart')}
          description={t('settings.device.power.restartDescription')}
        >
          <Button loading={restarting} disabled={busy} onClick={() => void reboot()}>
            {t('settings.device.power.restartButton')}
          </Button>
        </SettingRow>
        <SettingRow label={title} description={explanation}>
          <Button danger loading={busy} disabled={restarting} onClick={() => void shutdown()}>
            {t('settings.device.power.shutdown')}
          </Button>
        </SettingRow>
        <Checkbox
          checked={magicWake}
          disabled={busy || restarting}
          onChange={(e) => setMagicWake(e.target.checked)}
        >
          {t('settings.shutdown.magic')}
        </Checkbox>
      </Panel>
    </SettingsSection>
  );
};
