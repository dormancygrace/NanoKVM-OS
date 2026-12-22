import { ChangeEvent, useEffect, useRef, useState } from 'react';
import { useAuth } from '@/contexts/auth.ts';
import { Button, Divider, Input, List, Select } from 'antd';
import type { InputRef } from 'antd';
import clsx from 'clsx';
import { useSetAtom } from 'jotai';
import {
  CheckIcon,
  Eye,
  EyeClosed,
  NetworkIcon,
  Pencil,
  SendIcon,
  Trash2Icon,
  XIcon
} from 'lucide-react';
import { useTranslation } from 'react-i18next';

import { deleteWolMac, getWolInterfaces, getWolMacs, setWolMacName, wol } from '@/api/network.ts';
import { isHandledRequestError } from '@/lib/request-error.ts';
import { keyboardLockAtom } from '@/jotai/keyboard.ts';
import { MenuSubmenu } from '@/components/menu-item.tsx';
import { MenuRow, MenuTitle } from '@/components/ui/menu.tsx';

interface MacItem {
  name: string;
  mac: string;
  isShow: boolean;
  isName: boolean;
  isEdit: boolean;
}

export const Wol = () => {
  const { t } = useTranslation();
  const { account } = useAuth();
  const isAdmin = account.role === 'admin';

  const setKeyboardLock = useSetAtom(keyboardLockAtom);

  const [input, setInput] = useState('');
  const [status, setStatus] = useState('');
  const [log, setLog] = useState('');
  const [networkInterface, setNetworkInterface] = useState('');
  const [interfaces, setInterfaces] = useState<string[]>([]);

  const [macList, setMacList] = useState<MacItem[]>([]);

  const inputRef = useRef<InputRef>(null);

  // The toolbar can unmount with the submenu or its name editor open.
  useEffect(
    () => () => {
      setKeyboardLock({ source: 'wol-popover', locked: false });
      setKeyboardLock({ source: 'wol-edit-input', locked: false });
    },
    [setKeyboardLock]
  );

  function handleOpenChange(open: boolean) {
    if (open) {
      getMacs();
      getInterfaces();
      setKeyboardLock({ source: 'wol-popover', locked: true });
    } else {
      setInput('');
      setStatus('');
      setLog('');
      setKeyboardLock({ source: 'wol-popover', locked: false });
      setKeyboardLock({ source: 'wol-edit-input', locked: false });
    }
  }

  function getInterfaces() {
    getWolInterfaces()
      .then((rsp) => {
        if (rsp.code !== 0) {
          setInterfaces([]);
          setNetworkInterface('');
          return;
        }

        const available = rsp.data.interfaces as string[];
        setInterfaces(available);
        setNetworkInterface((current) => {
          if (available.includes(current)) return current;
          if (available.includes('eth0')) return 'eth0';
          return available[0] || '';
        });
      })
      .catch(showFailure);
  }

  function handleChange(e: ChangeEvent<HTMLInputElement>) {
    setInput(e.target.value);
  }

  // Requests here report failures in the popover's status line.
  function showFailure(error?: unknown, detail?: string) {
    if (isHandledRequestError(error)) return;
    setStatus('failed');
    setLog(detail || t('auth.error'));
  }

  function getMacs() {
    getWolMacs()
      .then((rsp) => {
        if (rsp.code !== 0) {
          showFailure(undefined, rsp.msg);
          return;
        }

        const isEdit = false;
        const macList = rsp.data.macs
          .map((item: string) => item.trim())
          .filter((item: string) => item !== '')
          .map((item: string) => {
            const separator = item.search(/\s/);
            const mac = separator === -1 ? item : item.slice(0, separator);
            const name = separator === -1 ? '' : item.slice(separator).trim();
            const isName = name !== '';
            const isShow = !isName;
            return { name, mac, isShow, isName, isEdit };
          });

        setMacList(macList);
      })
      .catch(showFailure);
  }

  function toggleShow(mac: string) {
    setMacList((list) =>
      list.map((item) => (item.mac === mac ? { ...item, isShow: !item.isShow } : item))
    );
  }

  function editMac(mac: string, isEdit: boolean) {
    setMacList((list) =>
      list.map((item) => (item.mac === mac ? { ...item, isEdit: !isEdit } : item))
    );
  }

  async function saveMacName(mac: string, value: string) {
    value = value.trim();
    if (!value) return;

    try {
      const rsp = await setWolMacName(mac, value);
      if (rsp.code !== 0) {
        showFailure(undefined, rsp.msg);
        return;
      }
      getMacs();
    } catch (err) {
      showFailure(err);
    }
  }

  function deleteMac(mac: string) {
    deleteWolMac(mac)
      .then((rsp) => {
        if (rsp.code !== 0) {
          showFailure(undefined, rsp.msg);
          return;
        }
        getMacs();
      })
      .catch(showFailure);
  }

  function wake(mac?: string) {
    if (status === 'loading' || !networkInterface) return;

    const value = (mac ? mac : input).trim();
    if (!value) return;

    setStatus('loading');
    setLog(t('wol.sending'));

    wol(value, networkInterface)
      .then((rsp) => {
        if (rsp.code !== 0) {
          setStatus('failed');
          setLog(rsp.msg);
          return;
        }

        setStatus('success');
        setLog(t('wol.sent'));
        getMacs();
        setInput('');
      })
      .catch(showFailure);
  }

  const content = (
    <div className="@container w-[360px] max-w-full min-w-0">
      <MenuTitle>{t('wol.title')}</MenuTitle>

      <Divider style={{ margin: '10px 0 10px 0' }} />

      <div className="w-full space-y-1 py-3">
        <div className="grid grid-cols-[minmax(0,1fr)_auto] items-center gap-1 @min-[300px]:grid-cols-[minmax(100px,max-content)_minmax(0,1fr)_auto]">
          <Select
            className="col-span-2 min-w-0 @min-[300px]:col-span-1"
            value={networkInterface || undefined}
            placeholder={t('wol.interface')}
            aria-label={t('wol.interface')}
            options={interfaces.map((name) => ({ label: name, value: name }))}
            onChange={setNetworkInterface}
          />
          <Input
            className="min-w-0"
            ref={inputRef}
            value={input}
            placeholder={t('wol.input')}
            onChange={handleChange}
            onPressEnter={() => wake()}
          />
          <Button type="primary" disabled={!networkInterface} onClick={() => wake()}>
            {t('wol.ok')}
          </Button>
        </div>

        {status && (
          <div
            className={clsx(
              'max-w-[300px] text-sm wrap-break-word',
              status === 'failed' ? 'text-danger' : 'text-success'
            )}
          >
            {log}
          </div>
        )}
      </div>

      {macList.length > 0 && (
        <List
          itemLayout="horizontal"
          dataSource={macList}
          renderItem={(item) => (
            <List.Item className="flex w-full items-center justify-between gap-2 py-2">
              <div className="min-h-[32px] min-w-0 flex-1 [overflow-wrap:anywhere]">
                {item.isEdit ? (
                  <Input
                    autoFocus
                    aria-label={t('wol.name')}
                    placeholder={t('wol.name')}
                    onFocus={() => setKeyboardLock({ source: 'wol-edit-input', locked: true })}
                    onBlur={() => setKeyboardLock({ source: 'wol-edit-input', locked: false })}
                    defaultValue={item.name}
                    onPressEnter={(e) => saveMacName(item.mac, e.currentTarget.value)}
                  />
                ) : item.isShow ? (
                  item.mac
                ) : (
                  item.name
                )}
              </div>

              <div className="flex shrink-0 items-center space-x-1">
                {item.isName && (
                  <Button
                    type="text"
                    aria-label={item.isShow ? item.name : item.mac}
                    className="text-fg-muted hover:!bg-tint/10 !flex !h-8 !w-8 !min-w-8 !items-center !justify-center !p-0"
                    onClick={() => toggleShow(item.mac)}
                  >
                    {item.isShow ? <EyeClosed size={16} /> : <Eye size={16} />}
                  </Button>
                )}
                {isAdmin &&
                  (item.isEdit ? (
                    <>
                      <Button
                        type="text"
                        aria-label={t('wol.save')}
                        className="text-success hover:!bg-tint/10 !flex !h-8 !w-8 !min-w-8 !items-center !justify-center !p-0"
                        onClick={(event) => {
                          const input =
                            event.currentTarget.parentElement?.parentElement?.querySelector(
                              'input'
                            );
                          if (input) void saveMacName(item.mac, input.value);
                        }}
                      >
                        <CheckIcon size={18} />
                      </Button>
                      <Button
                        type="text"
                        aria-label={t('wol.cancel')}
                        className="text-fg-muted hover:!bg-tint/10 !flex !h-8 !w-8 !min-w-8 !items-center !justify-center !p-0"
                        onClick={() => editMac(item.mac, item.isEdit)}
                      >
                        <XIcon size={18} />
                      </Button>
                    </>
                  ) : (
                    <Button
                      type="text"
                      aria-label={t('wol.name')}
                      className="text-fg-muted hover:!bg-tint/10 !flex !h-8 !w-8 !min-w-8 !items-center !justify-center !p-0"
                      onClick={() => editMac(item.mac, item.isEdit)}
                    >
                      <Pencil size={16} />
                    </Button>
                  ))}
                <Button
                  type="text"
                  aria-label={t('wol.send')}
                  className="text-success hover:!bg-tint/10 !flex !h-8 !w-8 !min-w-8 !items-center !justify-center !p-0"
                  onClick={() => wake(item.mac)}
                >
                  <SendIcon size={16} />
                </Button>
                {isAdmin && (
                  <Button
                    type="text"
                    aria-label={t('wol.remove')}
                    className="text-danger hover:!bg-tint/10 !flex !h-8 !w-8 !min-w-8 !items-center !justify-center !p-0"
                    onClick={() => deleteMac(item.mac)}
                  >
                    <Trash2Icon size={16} />
                  </Button>
                )}
              </div>
            </List.Item>
          )}
        />
      )}
    </div>
  );

  return (
    <MenuSubmenu
      title={t('wol.title')}
      content={content}
      // a form: it opens on a click and stays while it is typed in
      popoverProps={{
        trigger: 'click',
        placement: 'rightTop',
        arrow: false,
        align: { offset: [14, 0] },
        onOpenChange: handleOpenChange
      }}
    >
      <MenuRow icon={<NetworkIcon size={16} />}>{t('wol.title')}</MenuRow>
    </MenuSubmenu>
  );
};
