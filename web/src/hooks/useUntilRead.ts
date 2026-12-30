import { useEffect, useState } from 'react';

import { readWhileVisible } from '@/lib/visible-poll.ts';

// The device took a job and has not told how it goes yet: reads until one
// answer comes, which goes to told. read must not change between renders.
export function useUntilRead<T>(read: () => Promise<T | undefined>) {
  const [waiting, setWaiting] = useState<{ told: (now: T) => void }>();
  useEffect(() => {
    if (!waiting) return;
    let over = false;
    const stop = readWhileVisible(async () => {
      const now = await read();
      if (now === undefined || over) return;
      over = true;
      setWaiting(undefined);
      waiting.told(now);
    }, 1000);
    return () => {
      over = true;
      stop();
    };
  }, [waiting, read]);
  return { pending: !!waiting, follow: (told: (now: T) => void) => setWaiting({ told }) };
}
