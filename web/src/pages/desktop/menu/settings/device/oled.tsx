import { useEffect, useRef, useState } from 'react';
import { Alert, Button, Input, Select, Switch } from 'antd';
import { ScreenShareOff } from 'lucide-react';
import { useTranslation } from 'react-i18next';

import * as api from '@/api/vm.ts';
import { LatestValueQueue } from '@/lib/latest-value-queue.ts';
import { showRequestError } from '@/lib/show-request-error.ts';
import { Panel, SettingRow, SettingsSection } from '@/components/ui/settings.tsx';

import { OledEditor } from './oled-editor.tsx';

function LCDInput({ input, initial }: { input: keyof api.LCDInputs; initial: boolean }) {
  const { t } = useTranslation();
  const [enabled, setEnabled] = useState(initial);
  const [saving, setSaving] = useState(false);
  const id = 'device-lcd-' + input;

  async function change(value: boolean) {
    setSaving(true);
    try {
      const rsp = await api.setLCDInput(input, value);
      if (rsp.code === 0) setEnabled(value);
      else showRequestError(rsp, 'settings.device.lcd.failed');
    } catch (err) {
      showRequestError(err, 'settings.device.lcd.failed');
    } finally {
      setSaving(false);
    }
  }

  return (
    <SettingRow
      label={t(`settings.device.display.${input}`)}
      description={t(`settings.device.display.${input}Help`)}
      htmlFor={id}
    >
      <Switch
        id={id}
        aria-describedby={id + '-description'}
        checked={enabled}
        loading={saving}
        onChange={change}
      />
    </SettingRow>
  );
}

// The code that opens the computer's power buttons in the LCD's menu. It is
// only ever sent, never read back: the device says whether one is set.
function LCDCode({ initial }: { initial: boolean }) {
  const { t } = useTranslation();
  const [isSet, setIsSet] = useState(initial);
  const [code, setCode] = useState('');
  const [saving, setSaving] = useState(false);

  async function save(value: string) {
    setSaving(true);
    try {
      const rsp = await api.setLCDCode(value);
      if (rsp.code === 0) {
        setIsSet(value !== '');
        setCode('');
      } else showRequestError(rsp, 'settings.device.lcd.failed');
    } catch (err) {
      showRequestError(err, 'settings.device.lcd.failed');
    } finally {
      setSaving(false);
    }
  }

  return (
    <SettingRow
      label={t('settings.device.display.code')}
      description={t('settings.device.display.codeHelp')}
      htmlFor="device-lcd-code"
    >
      <div className="flex flex-wrap items-center justify-end gap-2">
        <Input.Password
          id="device-lcd-code"
          aria-describedby="device-lcd-code-description"
          style={{ width: 110 }}
          value={code}
          maxLength={4}
          inputMode="numeric"
          autoComplete="off"
          placeholder={isSet ? t('settings.device.display.codeIsSet') : undefined}
          onChange={(event) => setCode(event.target.value.replace(/\D/g, ''))}
        />
        <Button
          type="primary"
          disabled={code.length !== 4}
          loading={saving}
          onClick={() => save(code)}
        >
          {t('settings.device.display.codeSave')}
        </Button>
        {isSet && (
          <Button danger disabled={saving} onClick={() => save('')}>
            {t('settings.device.display.codeRemove')}
          </Button>
        )}
      </div>
    </SettingRow>
  );
}

// The device's own screen: an OLED with a layout that can be edited, or (Pro)
// an LCD with a knob that drives its menu and a touch panel that wakes it.
// Which one is there is what the device says, not its model.
export const Oled = ({ open }: { open: (page: string) => void }) => {
  const { t } = useTranslation();
  const [isOLEDExist, setIsOLEDExist] = useState(false);
  const [isLoading, setIsLoading] = useState(true);
  const [lcd, setLCD] = useState<api.LCDSettings>();
  const [sleep, setSleep] = useState(-1);
  const [loadError, setLoadError] = useState(false);
  const [editing, setEditing] = useState(false);
  const lastTimeout = useRef(60);
  const updateQueue = useRef<LatestValueQueue<number> | null>(null);

  if (!updateQueue.current && !isLoading) {
    const failure = lcd ? 'settings.device.lcd.failed' : 'settings.device.oled.failed';
    updateQueue.current = new LatestValueQueue(async (value) => {
      try {
        const rsp = await api.setOLED(value);
        if (rsp.code !== 0) showRequestError(rsp, failure);
      } catch (err) {
        showRequestError(err, failure);
      }
    });
  }

  useEffect(() => {
    let disposed = false;
    api
      .getOLED()
      .then((rsp) => {
        if (disposed) return;
        if (rsp.code !== 0) {
          setLoadError(true);
          return;
        }
        setLCD(rsp.data.lcd);
        setIsOLEDExist(rsp.data.exist);
        setSleep(rsp.data.sleep);
        if (rsp.data.sleep >= 0) lastTimeout.current = rsp.data.sleep;
      })
      .catch(() => {
        if (!disposed) setLoadError(true);
      })
      .finally(() => {
        if (!disposed) setIsLoading(false);
      });
    return () => {
      disposed = true;
    };
  }, []);

  const options = [0, 15, 30, 60, 180, 300, 600, 1800, 3600].map((duration) => ({
    value: duration,
    label: t(`settings.device.oled.${duration}`)
  }));

  function update(value: number) {
    if (isLoading) return;
    setSleep(value);
    if (value >= 0) lastTimeout.current = value;
    void updateQueue.current?.enqueue(value);
  }

  if (loadError) return <Alert type="error" showIcon message={t('error.requestFailed')} />;
  if (isLoading) return null;

  return (
    <SettingsSection title={t('settings.device.display.title')}>
      <Panel className="space-y-4">
        <SettingRow
          label={t('settings.device.display.enabled')}
          description={
            isOLEDExist
              ? t(lcd ? 'settings.device.display.lcd' : 'settings.device.display.oled')
              : t('settings.device.display.missing')
          }
          htmlFor="device-oled"
        >
          {isOLEDExist ? (
            <Switch
              id="device-oled"
              aria-describedby="device-oled-description"
              checked={sleep >= 0}
              onChange={(enabled) => update(enabled ? lastTimeout.current : -1)}
            />
          ) : (
            <span className="text-fg-muted">
              <ScreenShareOff size={16} />
            </span>
          )}
        </SettingRow>
        {isOLEDExist && sleep >= 0 && (
          <SettingRow label={t('settings.device.display.sleep')} htmlFor="device-oled-sleep">
            <Select
              id="device-oled-sleep"
              style={{ width: 180 }}
              value={sleep}
              options={options}
              onChange={update}
            />
          </SettingRow>
        )}
        {isOLEDExist && !lcd && (
          <SettingRow
            label={t('settings.device.oled.layout')}
            description={t('settings.device.oled.layoutDescription')}
          >
            <Button onClick={() => setEditing(true)}>{t('settings.device.oled.edit')}</Button>
          </SettingRow>
        )}
        {editing && !lcd && (
          <OledEditor open onClose={() => setEditing(false)} displayOff={sleep < 0} />
        )}
        {lcd && isOLEDExist && (
          <>
            {lcd.saver && (
              <SettingRow
                label={t('settings.device.saver.title')}
                description={t(`settings.device.saver.picture.${lcd.saver.picture}`)}
              >
                <Button onClick={() => open('system-screensaver')}>
                  {t('settings.device.saver.choose')}
                </Button>
              </SettingRow>
            )}
            <LCDInput input="touch" initial={lcd.touch} />
            <LCDInput input="knob" initial={lcd.knob} />
            <LCDCode initial={lcd.code} />
          </>
        )}
      </Panel>
    </SettingsSection>
  );
};
