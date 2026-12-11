import { useRef, useState } from 'react';
import { Alert, Checkbox, Modal } from 'antd';
import { Trash2Icon } from 'lucide-react';

import { MenuRow } from '@/components/ui/menu.tsx';

type ExtensionUninstallProps = {
  // The texts, translated by the extension that uses this.
  label: string;
  description: string;
  purgeLabel: string;
  // What removing the extension leaves behind or cuts off.
  warning?: string;
  okText: string;
  cancelText: string;
  // Shown when the request fails without a message of its own.
  failedText: string;
  uninstall: (purge: boolean) => Promise<{ code: number; msg?: string }>;
  onSuccess: () => void;
};

// The "Uninstall" row of a VPN extension's menu and the dialog it opens:
// the same for Tailscale, ZeroTier and NetBird.
export const ExtensionUninstall = ({
  label,
  description,
  purgeLabel,
  warning,
  okText,
  cancelText,
  failedText,
  uninstall,
  onSuccess
}: ExtensionUninstallProps) => {
  const [isLoading, setIsLoading] = useState(false);
  const [isModalOpen, setIsModalOpen] = useState(false);
  const [purge, setPurge] = useState(false);
  const [errMsg, setErrMsg] = useState('');
  // React state does not update synchronously. Keep the request lock in a ref
  // as well so a rapid second confirmation or a close event cannot slip
  // through before the loading render has committed.
  const inFlight = useRef(false);

  function run() {
    if (inFlight.current) return;
    inFlight.current = true;
    setIsLoading(true);
    setErrMsg('');

    uninstall(purge)
      .then((rsp) => {
        if (rsp.code !== 0) {
          setErrMsg(rsp.msg || failedText);
          return;
        }

        setIsModalOpen(false);
        // Only a confirmed success is safe to refresh. On a rejected request
        // or a transport failure the server may have stopped or partly removed
        // the extension; keep this dialog and its error visible for recovery.
        onSuccess();
      })
      .catch((err: { message?: string } | undefined) => {
        setErrMsg(err?.message || failedText);
      })
      .finally(() => {
        inFlight.current = false;
        setIsLoading(false);
      });
  }

  const title = (
    <div className="text-danger flex items-center gap-1">
      <Trash2Icon size={16} />
      <span>{label}</span>
    </div>
  );

  return (
    <>
      <MenuRow
        onClick={() => {
          setPurge(false);
          setErrMsg('');
          setIsModalOpen(true);
        }}
      >
        {label}
      </MenuRow>

      <Modal
        title={title}
        open={isModalOpen}
        centered={true}
        okType="danger"
        okText={okText}
        cancelText={cancelText}
        onOk={run}
        // A failed uninstall can leave a partial device state. Do not allow the
        // result to disappear into a closed dialog while that request is still
        // in flight; after it resolves, the user can see and act on its error.
        onCancel={() => {
          if (!inFlight.current) setIsModalOpen(false);
        }}
        confirmLoading={isLoading}
        cancelButtonProps={{ disabled: isLoading }}
        closable={!isLoading}
        keyboard={!isLoading}
        maskClosable={!isLoading}
      >
        <div className="py-5">
          <p className="text-base">{description}</p>
          <Checkbox
            className="pt-3"
            checked={purge}
            disabled={isLoading}
            onChange={(e) => setPurge(e.target.checked)}
          >
            {purgeLabel}
          </Checkbox>
          {warning && <p className="text-fg-muted pt-2 text-sm">{warning}</p>}
          {errMsg && <Alert className="mt-3" type="error" showIcon message={errMsg} />}
        </div>
      </Modal>
    </>
  );
};
