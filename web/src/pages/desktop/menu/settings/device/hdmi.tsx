import { useEffect, useState } from 'react';
import { InputNumber, message, Switch } from 'antd';
import { useAtom } from 'jotai';
import { useTranslation } from 'react-i18next';

import * as api from '@/api/vm.ts';
import { changeCapture, refreshCapture } from '@/lib/capture-control.ts';
import { showRequestError } from '@/lib/show-request-error.ts';
import { isHdmiEnabledAtom } from '@/jotai/screen.ts';
import { SettingRow } from '@/components/ui/settings.tsx';

export const Hdmi = () => {
  const { t } = useTranslation();

  const [isHdmiEnabled] = useAtom(isHdmiEnabledAtom);

  const [isPcie, setIsPcie] = useState(false);
  const [receiverSleeps, setReceiverSleeps] = useState(false);
  const [isLoading, setIsLoading] = useState(false);
  const [output, setOutput] = useState<boolean>();
  const [isOutputLoading, setIsOutputLoading] = useState(false);
  const [idleTimeout, setIdleTimeout] = useState(0);
  const [idleTimeoutInput, setIdleTimeoutInput] = useState<number | null>(0);
  const [isIdleTimeoutLoading, setIsIdleTimeoutLoading] = useState(false);

  useEffect(() => {
    getHardware();
    getHdmiState();
  }, []);

  async function getHardware() {
    try {
      const rsp = await api.getHardware();
      if (rsp.code !== 0) {
        return;
      }

      setIsPcie(rsp.data?.version === 'PCIE');
    } catch (err) {
      showRequestError(err);
    }
  }

  async function getHdmiState() {
    setIsLoading(true);

    try {
      const rsp = await api.getHdmiState();
      if (rsp.code === 0) {
        await refreshCapture();
        const timeout = rsp.data.idleTimeout ?? 0;
        setIdleTimeout(timeout);
        setIdleTimeoutInput(timeout);
        setReceiverSleeps(rsp.data.receiverSleeps === true);
        setOutput(rsp.data.output);
      }
    } catch (err) {
      showRequestError(err);
    } finally {
      setIsLoading(false);
    }
  }

  function updateIdleTimeout() {
    if (
      isIdleTimeoutLoading ||
      idleTimeoutInput === null ||
      idleTimeoutInput < 0 ||
      idleTimeoutInput === idleTimeout
    ) {
      return;
    }

    setIsIdleTimeoutLoading(true);
    api
      .setHdmiIdleTimeout(idleTimeoutInput)
      .then((rsp) => {
        if (rsp.code !== 0) {
          setIdleTimeoutInput(idleTimeout);
          showRequestError(rsp);
          return;
        }

        setIdleTimeout(idleTimeoutInput);
      })
      .catch((err) => {
        setIdleTimeoutInput(idleTimeout);
        showRequestError(err);
      })
      .finally(() => {
        setIsIdleTimeoutLoading(false);
      });
  }

  async function updateOutput(enabled: boolean) {
    setIsOutputLoading(true);

    try {
      const rsp = await api.setHdmiOutput(enabled);
      if (rsp.code === 0) setOutput(enabled);
      else showRequestError(rsp);
    } catch (err) {
      showRequestError(err);
    } finally {
      setIsOutputLoading(false);
    }
  }

  async function setHdmiState() {
    if (isLoading) return;
    setIsLoading(true);

    try {
      await changeCapture(!isHdmiEnabled);
    } catch {
      message.error(t('capture.failed'));
    } finally {
      setIsLoading(false);
    }
  }

  if (!isPcie && !receiverSleeps) return null;

  return (
    <div className="space-y-4">
      <SettingRow
        label="HDMI"
        // Without the receiver the monitor output works on: only the capture stops.
        description={t(receiverSleeps ? 'capture.start' : 'settings.device.hdmi.description')}
        htmlFor="device-hdmi"
      >
        <Switch
          id="device-hdmi"
          aria-describedby="device-hdmi-description"
          checked={isHdmiEnabled}
          loading={isLoading}
          onChange={setHdmiState}
        />
      </SettingRow>

      <SettingRow
        label={t('settings.device.hdmi.idleTimeoutTitle')}
        description={t('settings.device.hdmi.idleTimeoutDescription')}
        htmlFor="device-hdmi-idle-timeout"
      >
        <InputNumber
          id="device-hdmi-idle-timeout"
          aria-describedby="device-hdmi-idle-timeout-description"
          style={{ width: 180 }}
          min={0}
          max={10080}
          precision={0}
          value={idleTimeoutInput}
          addonAfter={t('settings.device.hdmi.minutes')}
          disabled={isIdleTimeoutLoading}
          onChange={setIdleTimeoutInput}
          onBlur={updateIdleTimeout}
          onPressEnter={updateIdleTimeout}
        />
      </SettingRow>

      {output !== undefined && (
        <SettingRow
          label={t('settings.device.hdmi.output')}
          description={t('settings.device.hdmi.outputDescription')}
          htmlFor="device-hdmi-output"
        >
          <Switch
            id="device-hdmi-output"
            aria-describedby="device-hdmi-output-description"
            checked={output}
            loading={isOutputLoading}
            onChange={updateOutput}
          />
        </SettingRow>
      )}
    </div>
  );
};
