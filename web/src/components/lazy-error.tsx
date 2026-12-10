import { useState } from 'react';
import { Button } from 'antd';
import { useTranslation } from 'react-i18next';

import { interfaceUpdated } from '@/lib/retryable-lazy';

export function LazyRetryButton({ onRetry }: { onRetry: () => void }) {
  const { t } = useTranslation();
  const [checking, setChecking] = useState(false);

  return (
    <Button
      loading={checking}
      onClick={async (event) => {
        const button = event.currentTarget;
        setChecking(true);
        const updated = await interfaceUpdated();
        // The user may have closed the panel or switched settings pages during the check.
        if (!button.isConnected) return;
        setChecking(false);
        if (updated) window.location.reload();
        else onRetry();
      }}
    >
      {t('error.retry')}
    </Button>
  );
}

// A failed optional chunk stays local to its content. Retry a temporary
// failure; after an update removed the old asset URL, the retry reloads.
export function LazyError({ onRetry }: { onRetry: () => void }) {
  const { t } = useTranslation();
  return (
    <div role="alert" className="flex flex-wrap items-center gap-3 p-4">
      <span>{t('error.title')}</span>
      <LazyRetryButton onRetry={onRetry} />
    </div>
  );
}
