import { useEffect, useState } from 'react';
import { Alert, Button, Dropdown, Form, Input, InputNumber, Modal, Select, Spin } from 'antd';
import clsx from 'clsx';
import { CheckIcon, EllipsisIcon, PlusIcon, Trash2Icon } from 'lucide-react';
import { useTranslation } from 'react-i18next';

import { getSerialPorts, type SerialPort } from '@/api/hid-backend.ts';
import {
  deleteSerialProfile,
  getSerialProfiles,
  saveSerialProfile,
  type SerialProfile,
  type SerialProfiles
} from '@/api/terminal.ts';
import {
  hidBackendOwner,
  kvmSwitchOwner,
  portLabel,
  portOwnerName,
  reservedPort,
  uartPorts as serialPorts
} from '@/lib/serial-ports.ts';
import { pollWhileVisible } from '@/lib/visible-poll.ts';
import { PortBusyTag, PortName, PortOptionLabel } from '@/components/serial-port-option.tsx';

import { buildSerialQuery } from './validater';

type Editor = { mode: 'manual' | 'add' } | { mode: 'edit'; profile: SerialProfile };

type Fields = {
  name?: string;
  port: string;
  baud: number;
  parity: string;
  flowControl: string;
  dataBits: number;
  stopBits: number;
};

function SerialEditor({
  editor,
  ports,
  query,
  onClose,
  onConnect,
  onSave
}: {
  editor: Editor;
  // who has which port: a port of another function is marked, and not offered for a connection made now
  ports: SerialPort[];
  query?: string;
  onClose: () => void;
  onConnect: (query: string) => void;
  onSave: (data: SerialProfiles) => void;
}) {
  const { t } = useTranslation();
  const [form] = Form.useForm<Fields>();
  const [error, setError] = useState(false);
  const [saving, setSaving] = useState(false);
  const profile = editor.mode === 'edit' ? editor.profile : undefined;
  const manual = editor.mode === 'manual';
  const params = new URLSearchParams(profile?.query ?? (manual ? query : undefined));
  // a connection made now needs a free port: the first free one is offered, and none when both are taken
  const free = serialPorts.filter((device) => !reservedPort(ports, device));
  const wanted = params.get('port') ?? serialPorts[0];
  const chosen = Form.useWatch('port', form);
  const taken = manual ? reservedPort(ports, chosen ?? wanted) : undefined;
  useEffect(() => {
    if (!manual || !free.length) return;
    const now = form.getFieldValue('port') as string | undefined;
    if (now && reservedPort(ports, now)) form.setFieldValue('port', free[0]);
  }, [manual, ports, form, free]);
  const initialValues = {
    name: profile?.name,
    port: manual && reservedPort(ports, wanted) && free.length ? free[0] : wanted,
    baud: Number(params.get('baud') ?? 115200),
    parity: params.get('parity') ?? 'none',
    flowControl: params.get('flowControl') ?? 'none',
    dataBits: Number(params.get('dataBits') ?? 8),
    stopBits: Number(params.get('stopBits') ?? 1)
  };
  const parities = [
    { value: 'none', label: t('terminal.parityNone') },
    { value: 'even', label: t('terminal.parityEven') },
    { value: 'odd', label: t('terminal.parityOdd') }
  ];
  const flowControls = [
    { value: 'none', label: t('terminal.flowControlNone') },
    { value: 'soft', label: t('terminal.flowControlSoft') },
    { value: 'hard', label: t('terminal.flowControlHard') }
  ];

  async function submit(values: Fields) {
    if (saving) return;
    const serialQuery = buildSerialQuery({
      port: values.port,
      baud: String(values.baud),
      parity: values.parity,
      flowControl: values.flowControl,
      dataBits: String(values.dataBits),
      stopBits: String(values.stopBits)
    });
    if (!serialQuery) {
      form.setFields([{ name: 'baud', errors: [t('terminal.invalidParameters')] }]);
      return;
    }
    if (manual) {
      if (reservedPort(ports, values.port)) return;
      onConnect(serialQuery);
      return;
    }
    setSaving(true);
    setError(false);
    try {
      const response = await saveSerialProfile(values.name?.trim() ?? '', serialQuery, profile?.id);
      if (response.code === 0) {
        onSave(response.data);
        return;
      }
    } catch {
      // Show the same feedback for server and connection errors.
    }
    setSaving(false);
    setError(true);
  }

  return (
    <Modal
      open
      centered
      title={t(
        manual
          ? 'terminal.manualConnection'
          : profile
            ? 'terminal.editProfile'
            : 'terminal.addProfile'
      )}
      onCancel={() => {
        if (!saving) onClose();
      }}
      confirmLoading={saving}
      closable={!saving}
      cancelButtonProps={{ disabled: saving }}
      okButtonProps={{ disabled: Boolean(taken) }}
      onOk={form.submit}
      okText={t(manual ? 'terminal.connect' : 'terminal.saveProfile')}
      cancelText={t('terminal.cancel')}
    >
      <Form
        form={form}
        layout="vertical"
        initialValues={initialValues}
        onFinish={submit}
        className="pt-2"
      >
        {!manual && (
          <Form.Item
            name="name"
            label={t('terminal.profileName')}
            rules={[
              { required: true, whitespace: true, message: t('terminal.profileNameRequired') }
            ]}
          >
            <Input autoFocus maxLength={100} />
          </Form.Item>
        )}
        <div className="grid grid-cols-1 gap-x-4 min-[480px]:grid-cols-2">
          <Form.Item name="port" label={t('terminal.serialPort')}>
            <Select
              optionLabelProp="title"
              popupMatchSelectWidth={false}
              options={serialPorts.map((value) => {
                const reserved = reservedPort(ports, value);
                return {
                  value,
                  title: portLabel(value),
                  disabled: manual && Boolean(reserved),
                  label: reserved ? (
                    <PortOptionLabel port={reserved} busy />
                  ) : (
                    <PortName device={value} />
                  )
                };
              })}
            />
          </Form.Item>
          <Form.Item
            name="baud"
            label={t('terminal.baudrate')}
            rules={[{ required: true, message: t('terminal.invalidParameters') }]}
          >
            <InputNumber className="w-full!" controls={false} min={1} precision={0} />
          </Form.Item>
          <Form.Item name="parity" label={t('terminal.parity')}>
            <Select options={parities} />
          </Form.Item>
          <Form.Item name="flowControl" label={t('terminal.flowControl')}>
            <Select options={flowControls} />
          </Form.Item>
          <Form.Item name="dataBits" label={t('terminal.dataBits')}>
            <Select options={[5, 6, 7, 8].map((value) => ({ value }))} />
          </Form.Item>
          <Form.Item name="stopBits" label={t('terminal.stopBits')}>
            <Select options={[1, 2].map((value) => ({ value }))} />
          </Form.Item>
        </div>
        {taken && (
          <Alert
            className="mb-3"
            type="warning"
            showIcon
            title={
              free.length
                ? t('settings.serialPorts.profileBusyOther', {
                    device: portLabel(taken.device),
                    owner: portOwnerName(t, taken)
                  })
                : t('settings.serialPorts.noFreePort', {
                    ports: serialPorts
                      .map((device) => {
                        const port = reservedPort(ports, device);
                        return `${portLabel(device)} (${port ? portOwnerName(t, port) : ''})`;
                      })
                      .join(', '),
                    where: `${t('settings.kvmSwitch.menu')} → ${t('settings.kvmSwitch.connectionMenu')}`
                  })
            }
          />
        )}
        {error && <Alert type="error" title={t('terminal.profileStorageError')} />}
      </Form>
    </Modal>
  );
}

export function SerialProfilePicker({
  initialQuery,
  onConnect
}: {
  initialQuery?: string;
  onConnect: (query: string) => void;
}) {
  const { t } = useTranslation();
  const [profiles, setProfiles] = useState<SerialProfile[]>();
  const [selectedId, setSelectedId] = useState<string>();
  const [loadFailed, setLoadFailed] = useState(false);
  const [attempt, setAttempt] = useState(0);
  const [editor, setEditor] = useState<Editor>();
  const [removal, setRemoval] = useState<SerialProfile>();
  const [removeFailed, setRemoveFailed] = useState(false);
  const [removing, setRemoving] = useState(false);
  const [ports, setPorts] = useState<SerialPort[]>([]);
  const selected =
    profiles?.find((profile) => profile.id === selectedId) ??
    profiles?.find((profile) => profile.query === initialQuery) ??
    profiles?.[0];
  const params = new URLSearchParams(selected?.query);
  const parity = params.get('parity');
  const flow = params.get('flowControl');

  useEffect(() => {
    let active = true;
    void getSerialProfiles()
      .then((response) => {
        if (response.code !== 0) throw new Error(response.msg);
        if (active) setProfiles(response.data.profiles);
      })
      .catch(() => {
        if (active) setLoadFailed(true);
      });
    return () => {
      active = false;
    };
  }, [attempt]);

  // Who has the ports changes in the settings of the functions that use them, without this page.
  useEffect(() => {
    const read = async () => {
      try {
        const response = await getSerialPorts();
        if (response.code === 0) setPorts(response.data.ports);
      } catch {
        // The ports stay as last known: connecting to a busy one is refused by the server anyway.
      }
    };
    void read();
    return pollWhileVisible(() => void read(), 5000);
  }, []);
  const selectedPort = reservedPort(ports, params.get('port') ?? '');

  async function removeProfile() {
    if (!removal || removing) return;
    setRemoving(true);
    setRemoveFailed(false);
    try {
      const response = await deleteSerialProfile(removal.id);
      if (response.code === 0) {
        setProfiles(response.data.profiles);
        setRemoval(undefined);
        setRemoving(false);
        return;
      }
    } catch {
      // Keep the confirmation open so the user can retry.
    }
    setRemoveFailed(true);
    setRemoving(false);
  }

  return (
    <section className="@container mx-auto w-full max-w-3xl">
      <div className="mb-4 flex flex-wrap items-center justify-between gap-3">
        <h2 className="text-fg m-0 text-xl font-semibold">{t('terminal.profiles')}</h2>
        <Button
          disabled={!profiles}
          icon={<PlusIcon size={16} />}
          onClick={() => setEditor({ mode: 'add' })}
        >
          {t('terminal.addProfile')}
        </Button>
      </div>

      {loadFailed ? (
        <Alert
          type="error"
          title={t('terminal.profileLoadError')}
          action={
            <Button
              size="small"
              onClick={() => {
                setLoadFailed(false);
                setAttempt(attempt + 1);
              }}
            >
              {t('terminal.passwordRetry')}
            </Button>
          }
        />
      ) : !profiles ? (
        <div className="flex justify-center p-6">
          <Spin />
        </div>
      ) : selected ? (
        <div className="border-line bg-surface grid min-w-0 overflow-hidden rounded-xl border @min-[560px]:grid-cols-[minmax(160px,1fr)_2fr]">
          <div className="border-line bg-panel flex min-w-0 flex-col gap-1 border-b p-3 @min-[560px]:border-r @min-[560px]:border-b-0">
            {profiles.map((profile) => {
              const active = profile.id === selected.id;
              const summary = new URLSearchParams(profile.query);
              const reserved = reservedPort(ports, summary.get('port') ?? '');
              return (
                <button
                  key={profile.id}
                  type="button"
                  aria-pressed={active}
                  className={clsx(
                    'text-fg flex min-w-0 cursor-pointer items-start gap-2 rounded-lg border p-2.5 text-left',
                    active
                      ? 'border-accent/35 bg-accent/10'
                      : 'hover:bg-tint/10 border-transparent bg-transparent'
                  )}
                  onClick={() => setSelectedId(profile.id)}
                >
                  <span className="min-w-0 flex-1">
                    <span
                      className={clsx(
                        'block text-sm font-semibold wrap-anywhere',
                        reserved && 'text-fg-muted'
                      )}
                    >
                      {profile.name}
                    </span>
                    <code
                      className={clsx(
                        'text-fg-muted mt-1 block text-xs wrap-anywhere',
                        reserved && 'opacity-70'
                      )}
                    >
                      {portLabel(summary.get('port') ?? '')} · {summary.get('baud')}
                    </code>
                    {reserved && (
                      <span className="mt-1 block">
                        <PortBusyTag port={reserved} />
                      </span>
                    )}
                  </span>
                  {active && <CheckIcon className="text-accent shrink-0" size={16} />}
                </button>
              );
            })}
          </div>

          <div className="min-w-0 p-4 sm:p-5">
            <div className="border-line flex items-start justify-between gap-3 border-b pb-3">
              <h3 className="text-fg m-0 min-w-0 text-lg font-semibold wrap-anywhere">
                {selected.name}
              </h3>
              <Dropdown
                trigger={['click']}
                menu={{
                  items: [
                    {
                      key: 'remove',
                      label: t('terminal.deleteProfile'),
                      danger: true,
                      icon: <Trash2Icon size={15} />
                    }
                  ],
                  onClick: () => {
                    setRemoveFailed(false);
                    setRemoval(selected);
                  }
                }}
              >
                <Button
                  icon={<EllipsisIcon size={18} />}
                  aria-label={t('terminal.profileActions')}
                />
              </Dropdown>
            </div>

            <dl className="m-0 grid grid-cols-2 gap-x-4 gap-y-4 py-4 text-sm">
              {[
                [t('terminal.serialPort'), <PortName device={params.get('port') ?? ''} />],
                [t('terminal.baudrate'), <code>{params.get('baud')}</code>],
                [
                  t('terminal.parity'),
                  t(
                    parity === 'odd'
                      ? 'terminal.parityOdd'
                      : parity === 'even'
                        ? 'terminal.parityEven'
                        : 'terminal.parityNone'
                  )
                ],
                [
                  t('terminal.flowControl'),
                  t(
                    flow === 'soft'
                      ? 'terminal.flowControlSoft'
                      : flow === 'hard'
                        ? 'terminal.flowControlHard'
                        : 'terminal.flowControlNone'
                  )
                ],
                [t('terminal.dataBits'), params.get('dataBits')],
                [t('terminal.stopBits'), params.get('stopBits')]
              ].map(([label, value]) => (
                <div key={String(label)} className="min-w-0 wrap-anywhere">
                  <dt className="text-fg-muted mb-1 text-xs font-medium">{label}</dt>
                  <dd className="text-fg m-0">{value}</dd>
                </div>
              ))}
            </dl>
            {selectedPort && (
              <Alert
                className="mb-4"
                type="warning"
                showIcon
                title={
                  [hidBackendOwner, kvmSwitchOwner].includes(selectedPort.owner)
                    ? t('settings.serialPorts.profileBusy', {
                        device: portLabel(selectedPort.device),
                        owner: portOwnerName(t, selectedPort),
                        where: `${t('settings.kvmSwitch.menu')} → ${t('settings.kvmSwitch.connectionMenu')}`
                      })
                    : t('settings.serialPorts.profileBusyOther', {
                        device: portLabel(selectedPort.device),
                        owner: portOwnerName(t, selectedPort)
                      })
                }
              />
            )}
            <div className="border-line flex flex-wrap gap-2 border-t pt-3">
              <Button
                type="primary"
                disabled={Boolean(selectedPort)}
                onClick={() => onConnect(selected.query)}
              >
                {t('terminal.connect')}
              </Button>
              <Button onClick={() => setEditor({ mode: 'edit', profile: selected })}>
                {t('terminal.editProfile')}
              </Button>
            </div>
          </div>
        </div>
      ) : (
        <p className="border-line bg-surface text-fg-muted m-0 rounded-xl border p-6 text-center text-sm">
          {t('terminal.noProfiles')}
        </p>
      )}
      <div className="mt-4 flex justify-center">
        <Button onClick={() => setEditor({ mode: 'manual' })}>
          {t('terminal.manualConnection')}
        </Button>
      </div>

      {editor && (
        <SerialEditor
          editor={editor}
          ports={ports}
          query={initialQuery}
          onClose={() => setEditor(undefined)}
          onConnect={(query) => {
            setEditor(undefined);
            onConnect(query);
          }}
          onSave={(data) => {
            setProfiles(data.profiles);
            setSelectedId(data.selectedId);
            setEditor(undefined);
          }}
        />
      )}
      {removal && (
        <Modal
          open
          centered
          title={t('terminal.deleteProfile')}
          okText={t('terminal.deleteProfile')}
          cancelText={t('terminal.cancel')}
          okButtonProps={{ danger: true }}
          onCancel={() => {
            if (!removing) setRemoval(undefined);
          }}
          confirmLoading={removing}
          closable={!removing}
          cancelButtonProps={{ disabled: removing }}
          onOk={() => void removeProfile()}
        >
          <p className="wrap-anywhere">{removal.name}</p>
          {removeFailed && <Alert type="error" title={t('terminal.profileStorageError')} />}
        </Modal>
      )}
    </section>
  );
}
