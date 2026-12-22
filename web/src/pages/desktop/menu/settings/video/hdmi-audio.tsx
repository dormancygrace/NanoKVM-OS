import { useEffect, useState } from 'react';
import { Switch } from 'antd';
import { useTranslation } from 'react-i18next';

import { setHdmiAudio } from '@/api/vm.ts';
import { refreshLiveStatus, subscribeLiveStatus } from '@/lib/live-status.ts';
import { showRequestError } from '@/lib/show-request-error.ts';
import { SettingRow } from '@/components/ui/settings.tsx';

// Offered where the HDMI receiver captures audio (the Pro). Off hides HDMI in
// the console's audio menu and ends its listeners.
export const HdmiAudio = ({ admin }: { admin: boolean }) => {
  const { t } = useTranslation();
  const [card, setCard] = useState(false);
  const [enabled, setEnabled] = useState(false);
  const [loading, setLoading] = useState(false);

  useEffect(
    () =>
      subscribeLiveStatus((live) => {
        if (!live) return;
        setCard(Boolean(live.audio.hdmiCard));
        setEnabled(Boolean(live.audio.hdmi));
      }),
    []
  );

  async function change(on: boolean) {
    if (loading) return;
    setLoading(true);
    try {
      const rsp = await setHdmiAudio(on);
      if (rsp.code !== 0) showRequestError(rsp);
      else setEnabled(on);
      await refreshLiveStatus({ force: true });
    } catch (err) {
      showRequestError(err);
    } finally {
      setLoading(false);
    }
  }

  if (!card) return null;

  return (
    <SettingRow
      label={t('videoSettings.hdmiAudio')}
      description={t('videoSettings.hdmiAudioHint')}
      htmlFor="video-hdmi-audio"
    >
      <Switch
        id="video-hdmi-audio"
        aria-describedby="video-hdmi-audio-description"
        checked={enabled}
        disabled={!admin}
        loading={loading}
        onChange={(on) => void change(on)}
      />
    </SettingRow>
  );
};
