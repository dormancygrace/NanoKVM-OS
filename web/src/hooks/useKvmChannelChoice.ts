import { useCallback, useRef, useState } from 'react';
import { message } from 'antd';
import { useTranslation } from 'react-i18next';

import { selectKvmChannel } from '@/api/kvm-switch.ts';
import { channelOffered, useKvmSwitch } from '@/lib/kvm-switch.ts';
import { confirmAction } from '@/components/ui/confirm.ts';

// Asks the KVM switch for a channel, for whatever offers the channels (the console's toolbar, the overview's
// card), with the state of the switch kept current. pending: the channel being asked for, 0 when none is. The request goes on if what asked for it is
// taken away meanwhile (the card leads to the console at once): what the server says of each step is in the
// state everything shows.
export function useKvmChannelChoice() {
  const { t } = useTranslation();
  const { status, load, adopt } = useKvmSwitch();
  const [pending, setPending] = useState(0);
  const busy = useRef(false);
  const latest = useRef(status);
  latest.current = status;

  const choose = useCallback(
    async (channel: number, force = false) => {
      const current = latest.current;
      if (!current || busy.current || current.switching !== '') return;
      if (!channelOffered(current, channel)) return;
      busy.current = true;
      setPending(channel);
      // Shown at once: the server's own word of each step follows, and replaces this.
      adopt({ ...current, switching: 'releasing', requested: channel });
      let retry = false;
      try {
        const rsp = await selectKvmChannel(channel, force);
        if (rsp.code === 0) {
          adopt(rsp.data);
          const result = rsp.data.result;
          // (a switch that cannot say it followed: the screen asks which computer it shows)
          if (result?.needsConfirmation) return;
          if (result && !result.confirmed && !current.confirms && !current.trusted)
            void message.info(t('settings.kvmSwitch.notConfirmed'));
          else if (result && !result.usbReady)
            void message.warning(t('settings.kvmSwitch.usbNotReady'));
        } else if (!force && rsp.msg?.includes('released')) {
          // The keys held on the computer that is being left could not be lifted: the person decides.
          adopt(current);
          retry = await confirmAction({
            title: t('settings.kvmSwitch.forceQuestion'),
            content: rsp.msg,
            okText: t('settings.hidBackend.force'),
            danger: true
          });
        } else {
          void message.error(rsp.msg || t('settings.kvmSwitch.failed'));
          void load();
        }
      } catch {
        void message.error(t('settings.kvmSwitch.failed'));
        void load();
      } finally {
        busy.current = false;
        setPending(0);
      }
      if (retry) void choose(channel, true);
    },
    [adopt, load, t]
  );

  return { status, choose, pending };
}
