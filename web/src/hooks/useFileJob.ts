import { useCallback, useEffect, useRef, useState } from 'react';

import * as files from '@/api/files.ts';
import { readWhileVisible } from '@/lib/visible-poll.ts';

import { useOrder } from './useOrder.ts';

// The job on the NanoKVM that copies, moves or deletes files. It goes on
// without this page, which finds it again when it is opened.
export const useFileJob = () => {
  const [job, setJob] = useState<files.FileJob>();
  const [error, setError] = useState('');
  // Grows with every job that ends while the page is open: its result is
  // shown and the list is read again.
  const [finished, setFinished] = useState(0);
  // The NanoKVM took a job and has not told how it goes yet.
  const [pending, setPending] = useState(false);
  const active = pending || job?.state === 'running';
  const order = useOrder();
  // The job that is followed; 0 for the one that was just taken.
  const followed = useRef<number>(undefined);

  const read = useCallback(async () => {
    const question = order.ask();
    try {
      const rsp = await files.getFileJob();
      if (rsp.code !== 0 || !order.take(question)) return;
      const { id, state } = rsp.data;
      const before = followed.current;
      followed.current = state === 'running' ? id : undefined;
      setJob(rsp.data);
      setPending(false);
      if (before !== undefined && (state !== 'running' || (before && before !== id)))
        setFinished((value) => value + 1);
      return rsp.data;
    } catch {
      // The next read tells.
    }
  }, [order]);
  useEffect(() => void read(), [read]);
  // Also a job that was only just taken: a short one has ended by the first
  // answer.
  useEffect(
    () => (active ? readWhileVisible(async () => void (await read()), 1000) : undefined),
    [active, read]
  );

  async function start(request: Parameters<typeof files.startFileJob>[0]) {
    setError('');
    let reason = 'io';
    try {
      const rsp = await files.startFileJob(request);
      reason = rsp.code === 0 ? '' : rsp.msg;
    } catch {
      // The answer may be lost and the job run all the same.
      const now = await read();
      if (job && now && now.id !== job.id) reason = '';
    }
    setError(reason);
    if (reason) return false;
    // What was asked before tells about the job before.
    order.forget();
    followed.current = 0;
    setPending(true);
    return true;
  }

  return { job, pending, running: active, finished, error, start };
};
