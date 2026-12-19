import { useRef, useState } from 'react';
import { Alert, Button, Input, message, Modal, Switch } from 'antd';
import { useTranslation } from 'react-i18next';

import {
  getSSHKeys,
  removeSSHKey,
  setSSHKeysOnly,
  type SSHKey,
  type SSHKeySettings
} from '@/api/vm.ts';
import { showRequestError } from '@/lib/show-request-error.ts';

export const SshKeyList = () => {
  const { t } = useTranslation();
  const [open, setOpen] = useState(false);
  const [list, setList] = useState<SSHKeySettings>();
  const [selected, setSelected] = useState<SSHKey>();
  const [password, setPassword] = useState('');
  const [loading, setLoading] = useState(false);
  const [removing, setRemoving] = useState(false);
  const [changingPolicy, setChangingPolicy] = useState(false);
  const [failed, setFailed] = useState(false);
  const latestLoad = useRef(0);

  async function load() {
    const id = ++latestLoad.current;
    setLoading(true);
    setFailed(false);
    try {
      const rsp = await getSSHKeys();
      if (rsp.code !== 0) throw new Error(rsp.msg);
      if (id === latestLoad.current) setList(rsp.data);
    } catch {
      if (id === latestLoad.current) setFailed(true);
    } finally {
      if (id === latestLoad.current) setLoading(false);
    }
  }

  async function changePolicy(enabled: boolean) {
    setChangingPolicy(true);
    try {
      const rsp = await setSSHKeysOnly(enabled);
      if (rsp.code === 0) await load();
      else void message.error(t(rsp.code === -4 ? 'sshKeys.keyRequired' : 'sshKeys.policyFailed'));
    } catch (error) {
      showRequestError(error, 'sshKeys.policyFailed');
    } finally {
      setChangingPolicy(false);
    }
  }

  function cancelRemoval() {
    setSelected(undefined);
    setPassword('');
  }

  async function remove() {
    if (!selected || !password || removing) return;
    setRemoving(true);
    try {
      const rsp = await removeSSHKey(selected.fingerprint, password);
      if (rsp.code !== 0) {
        void message.error(
          t(
            rsp.code === -4
              ? 'sshKeys.lastKey'
              : rsp.code === -3
                ? 'auth.invalidCurrentPassword'
                : 'sshKeys.removeFailed'
          )
        );
        return;
      }
      cancelRemoval();
      await load();
    } catch (error) {
      showRequestError(error, 'sshKeys.removeFailed');
    } finally {
      setRemoving(false);
      setPassword('');
    }
  }

  return (
    <>
      <Button
        onClick={() => {
          setOpen(true);
          void load();
        }}
      >
        {t('sshKeys.view')}
      </Button>
      <Modal
        title={t('sshKeys.title')}
        open={open}
        onCancel={() => setOpen(false)}
        footer={null}
        loading={loading}
      >
        {failed ? (
          <Alert
            type="error"
            showIcon
            title={t('sshKeys.listFailed')}
            action={<Button onClick={() => void load()}>{t('sshKeys.reload')}</Button>}
          />
        ) : (
          list && (
            <div className="max-h-[55dvh] space-y-3 overflow-y-auto">
              {list.keysOnlyAvailable && (
                <div>
                  <label className="flex items-center gap-2">
                    <Switch
                      checked={list.keysOnly}
                      loading={changingPolicy}
                      disabled={changingPolicy || removing}
                      onChange={(enabled) => void changePolicy(enabled)}
                    />
                    {t('sshKeys.keysOnly')}
                  </label>
                  <p className="text-fg-muted mt-2 text-xs">{t('sshKeys.keysOnlyHelp')}</p>
                </div>
              )}
              {list.keys.length === 0 && <p>{t('sshKeys.empty')}</p>}
              {list.keys.map((key) => (
                <div key={key.fingerprint} className="flex items-start justify-between gap-3">
                  <div className="min-w-0">
                    <p className="break-all">{key.comment || key.type}</p>
                    <p className="text-fg-muted font-mono text-xs break-all">{key.fingerprint}</p>
                    {key.comment && <p className="text-fg-muted text-xs">{key.type}</p>}
                  </div>
                  <Button danger disabled={changingPolicy} onClick={() => setSelected(key)}>
                    {t('sshKeys.remove')}
                  </Button>
                </div>
              ))}
              {list.unsupported > 0 && <Alert type="warning" title={t('sshKeys.unsupported')} />}
            </div>
          )
        )}
      </Modal>
      <Modal
        title={t('sshKeys.removeTitle')}
        open={!!selected}
        onCancel={() => {
          if (!removing) cancelRemoval();
        }}
        onOk={() => void remove()}
        okText={t('sshKeys.remove')}
        cancelText={t('auth.cancel')}
        okButtonProps={{ danger: true, disabled: !password }}
        cancelButtonProps={{ disabled: removing }}
        confirmLoading={removing}
        closable={!removing}
        maskClosable={!removing}
        destroyOnHidden
      >
        <p className="mb-2">{t('sshKeys.removeHelp')}</p>
        <p className="font-mono text-xs break-all">{selected?.fingerprint}</p>
        <label className="mt-4 mb-2 block" htmlFor="ssh-key-removal-password">
          {t('auth.placeholderCurrentPassword')}
        </label>
        <Input.Password
          id="ssh-key-removal-password"
          value={password}
          disabled={removing}
          autoComplete="current-password"
          onChange={(event) => setPassword(event.target.value)}
        />
      </Modal>
    </>
  );
};
