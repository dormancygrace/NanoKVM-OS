import { useCallback, useEffect, useState } from 'react';

import * as files from '@/api/files.ts';
import { readWhileVisible } from '@/lib/visible-poll.ts';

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
  const running = job?.state === 'running';

  const read = useCallback(async () => {
    try {
      const rsp = await files.getFileJob();
      if (rsp.code !== 0) return;
      setJob(rsp.data);
      return rsp.data;
    } catch {
      // The next read tells.
    }
  }, []);
  useEffect(() => void read(), [read]);
  // Until one read succeeds: a short job has ended by then, a longer one is
  // followed below.
  useEffect(() => {
    if (!pending) return;
    let settled = false;
    const stop = readWhileVisible(async () => {
      const now = await read();
      if (!now || settled) return;
      settled = true;
      setPending(false);
      if (now.state !== 'running') setFinished((value) => value + 1);
    }, 1000);
    return () => {
      settled = true;
      stop();
    };
  }, [pending, read]);
  useEffect(() => {
    if (!running || !job) return;
    const stop = readWhileVisible(async () => void (await read()), 1000);
    return () => {
      stop();
      setFinished((value) => value + 1);
    };
    // One poll for each job, not for each answer.
    // eslint-disable-next-line react-hooks/exhaustive-deps
  }, [running, job?.id, read]);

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
    setPending(true);
    return true;
  }

  return { job, pending, running: running || pending, finished, error, start };
};
