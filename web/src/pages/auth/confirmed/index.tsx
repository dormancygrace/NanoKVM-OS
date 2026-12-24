import { useEffect } from 'react';
import { Alert, Button } from 'antd';
import { useTranslation } from 'react-i18next';
import { useSearchParams } from 'react-router-dom';

import { signInProblem } from '@/lib/sign-in-problem.ts';
import { Head } from '@/components/head.tsx';

/*
 * Where the window of a confirmation at the OpenID Connect provider ends
 * (components/recheck-dialog.tsx). It closes itself; the page that opened it
 * asks the server whether the confirmation came.
 */
export const Confirmed = () => {
  const { t } = useTranslation();
  const [searchParams] = useSearchParams();
  const problem = searchParams.get('sso');

  useEffect(() => {
    if (!problem) window.close();
  }, [problem]);

  return (
    <>
      <Head title={t('head.login')} />
      <div className="flex h-screen w-screen flex-col items-center justify-center gap-4 p-4">
        <Alert
          type={problem ? 'error' : 'success'}
          showIcon
          title={problem ? t(signInProblem(problem)) : t('recheck.confirmed')}
        />
        <Button onClick={() => window.close()}>{t('recheck.close')}</Button>
      </div>
    </>
  );
};
