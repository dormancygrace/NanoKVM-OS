import { useCallback, useEffect, useRef, useState } from 'react';
import { useTranslation } from 'react-i18next';

import { getHidBackend, setHidBackend } from '@/api/hid-backend.ts';
import type { HidBackendName, HidBackendStatus } from '@/api/hid-backend.ts';
import { portConflict, type SaveResult } from '@/lib/serial-ports.ts';
import { confirmAction } from '@/components/ui/confirm.ts';

type Draft = {
  backend: HidBackendName;
  device: string;
  baud: number;
  address: number;
  responseTimeoutMs: number;
};

const draftOf = (s: HidBackendStatus): Draft => ({
  backend: s.backend,
  device: s.device,
  baud: s.baud,
  address: s.address,
  responseTimeoutMs: s.responseTimeoutMs
});

const sameDraft = (a: Draft, b: Draft) =>
  a.backend === b.backend &&
  (a.backend === 'gadget' ||
    (a.device === b.device &&
      a.baud === b.baud &&
      a.address === b.address &&
      a.responseTimeoutMs === b.responseTimeoutMs));

// The setting of the HID transport as a form: what the server has, what is being edited, and its saving. The
// page's one Apply saves it together with the switch's form.
export function useHidForm() {
  const { t } = useTranslation();
  const [status, setStatus] = useState<HidBackendStatus>();
  const [draft, setDraft] = useState<Draft>();
  const [busy, setBusy] = useState(false);
  const [error, setError] = useState('');
  const [loadFailed, setLoadFailed] = useState(false);
  const editing = useRef(false);

  // An answer without the list of ports (an older server) keeps the list last read.
  const adopt = useCallback((next: HidBackendStatus, replaceDraft: boolean) => {
    setStatus((previous) => ({ ...next, ports: next.ports ?? previous?.ports ?? [] }));
    if (replaceDraft) setDraft(draftOf(next));
  }, []);

  const load = useCallback(
    async (replaceDraft: boolean) => {
      try {
        const rsp = await getHidBackend();
        if (rsp.code !== 0) throw new Error(rsp.msg);
        setLoadFailed(false);
        adopt(rsp.data, replaceDraft || !editing.current);
      } catch {
        setLoadFailed(true);
      }
    },
    [adopt]
  );

  useEffect(() => {
    void load(true);
    // the state of the chip and who has which port change without this page
    const timer = window.setInterval(() => void load(false), 3000);
    return () => window.clearInterval(timer);
  }, [load]);

  const dirty = Boolean(status && draft && !sameDraft(draft, draftOf(status)));

  // approved: the person agreed to this change in this Apply already (it is being tried again).
  async function save({ force = false, approved = false } = {}): Promise<SaveResult> {
    if (!status || !draft || busy) return 'failed';
    if (!dirty) return 'saved';
    if (!force && !approved && draft.backend !== status.backend) {
      const confirmed = await confirmAction({
        title: t(`settings.hidBackend.confirm.${draft.backend}`),
        content: t('settings.hidBackend.confirmDescription'),
        danger: true
      });
      if (!confirmed) return 'cancelled';
    }
    setBusy(true);
    setError('');
    try {
      const rsp = await setHidBackend({
        backend: draft.backend,
        ...(draft.backend === 'ch9329'
          ? {
              device: draft.device,
              baud: draft.baud,
              address: draft.address,
              responseTimeoutMs: draft.responseTimeoutMs
            }
          : {}),
        force
      });
      if (rsp.code === 0) {
        editing.current = false;
        adopt(rsp.data, true);
        return 'saved';
      }
      // the server's text says what stands in the way (a port in use, a key that cannot be released)
      setError(rsp.msg || t('settings.hidBackend.failed'));
      if (portConflict(rsp.msg)) {
        void load(false);
        return 'conflict';
      }
    } catch {
      setError(t('settings.hidBackend.failed'));
    } finally {
      setBusy(false);
    }
    void load(false);
    return 'failed';
  }

  return {
    status,
    draft,
    busy,
    error,
    loadFailed,
    dirty,
    // the change gives a port back: saved before a form that may want that port
    frees: Boolean(status && draft && status.backend === 'ch9329' && draft.backend === 'gadget'),
    canForce: error.includes('release'),
    save,
    set: (patch: Partial<Draft>) => {
      if (!draft) return;
      editing.current = true;
      setDraft({ ...draft, ...patch });
      setError('');
    },
    reset: () => {
      editing.current = false;
      if (status) setDraft(draftOf(status));
      setError('');
    }
  };
}

export type HidForm = ReturnType<typeof useHidForm>;
