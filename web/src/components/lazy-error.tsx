import { Button } from 'antd';
import { useTranslation } from 'react-i18next';

import { retryOrReload } from '@/lib/retryable-lazy';

// A failed optional chunk stays local to its content. Retry a temporary
// failure; after an update removed the old asset URL, the retry reloads.
export function LazyError({ onRetry }: { onRetry: () => void }) {
  const { t } = useTranslation();
  return (
    <div role="alert" className="flex flex-wrap items-center gap-3 p-4">
      <span>{t('error.title')}</span>
      <Button onClick={() => void retryOrReload(onRetry)}>{t('error.retry')}</Button>
    </div>
  );
}
