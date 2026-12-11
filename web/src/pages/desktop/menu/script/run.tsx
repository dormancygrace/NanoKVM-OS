import { useEffect, useEffectEvent, useRef, useState } from 'react';
import { Button, Card, Modal, Spin } from 'antd';
import { useTranslation } from 'react-i18next';

import * as api from '@/api/script';
import { dialogWidth } from '@/components/ui/dialog.ts';
import { Spinner } from '@/components/ui/spinner.tsx';

import { offerPython } from './python.ts';

type RunProps = {
  script: string;
  setIsRunning: (isRunning: boolean) => void;
};

export const Run = ({ script, setIsRunning }: RunProps) => {
  const { t } = useTranslation();
  const [state, setState] = useState('');
  const [log, setLog] = useState('');

  const execution = useRef<{ script: string; result: ReturnType<typeof api.runScript> } | null>(
    null
  );
  const failureMessage = useEffectEvent(() => t('script.runFailed'));
  const pythonMissing = useEffectEvent(() => void offerPython(t));

  useEffect(() => {
    let disposed = false;
    setState('running');
    setLog('');
    // Effect replay must observe the same execution, not run the command twice.
    if (execution.current?.script !== script) {
      execution.current = { script, result: api.runScript(script, 'foreground') };
    }
    execution.current.result
      .then((rsp) => {
        if (disposed) return;
        if (rsp.code !== 0) {
          setLog(rsp.msg);
          setState('failed');
          if (rsp.code === api.PYTHON_MISSING) pythonMissing();
          return;
        }

        setState('success');
        setLog(rsp.data.log);
      })
      .catch(() => {
        if (disposed) return;
        setLog(failureMessage());
        setState('failed');
      });
    return () => {
      disposed = true;
    };
  }, [script]);

  return (
    <Modal
      title={script}
      width={dialogWidth.large}
      closable={false}
      footer={null}
      style={{ top: 60 }}
      open={true}
    >
      {state === 'running' ? (
        <div className="flex h-[300px] items-center justify-center">
          <Spin indicator={<Spinner size={32} className="text-accent" />} />
        </div>
      ) : (
        <Card className="h-[600px] overflow-auto font-mono whitespace-pre-line">{log}</Card>
      )}

      <div className="mt-5 flex justify-center">
        <Button type="primary" onClick={() => setIsRunning(false)}>
          {t('script.close')}
        </Button>
      </div>
    </Modal>
  );
};
