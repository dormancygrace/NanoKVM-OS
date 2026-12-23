import { useCallback, useEffect, useRef, useState } from 'react';
import { Alert, Button, Form, Input, InputNumber, message, Select, Switch, Tabs } from 'antd';
import { useAtom, useAtomValue } from 'jotai';
import { ChevronDownIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';

import {
  configureBmc,
  getBmcStatus,
  type BmcSettings,
  type BmcStatus,
  type IpmiDaemonStatus
} from '@/api/bmc.ts';
import { getSerialPorts, type SerialPort } from '@/api/hid-backend.ts';
import { formatDeviceTime } from '@/lib/date-time.ts';
import {
  consoleOwners,
  portLabel,
  portOptions,
  serverMessage,
  usbSerialPort
} from '@/lib/serial-ports.ts';
import { pollWhileVisible } from '@/lib/visible-poll.ts';
import { bmcTabAtom } from '@/jotai/settings.ts';
import { timePreferencesAtom } from '@/hooks/useDeviceTime.ts';
import { PortOptionLabel } from '@/components/serial-port-option.tsx';
import { PageLoading } from '@/components/ui/page-loading.tsx';
import { Panel, SettingRow, SettingsSection, StatusBadge } from '@/components/ui/settings.tsx';

// The settings the server takes back as they are stored: the password stays.
const storedSettings = (status: BmcStatus): BmcSettings => ({
  redfish: status.redfish,
  ipmi: status.ipmi,
  username: status.username,
  password: '',
  ipmiPort: status.ipmiPort,
  holdSeconds: status.holdSeconds,
  powerLedConnected: status.powerLedConnected,
  virtualMedia: status.virtualMedia,
  discovery: status.discovery,
  sol: status.sol,
  solPort: status.solPort,
  solBaud: status.solBaud
});

// The settings that apply at once, each on its own.
type Immediate = 'redfish' | 'ipmi' | 'discovery' | 'sol' | 'solPort' | 'solBaud';

const solSpeeds = [9600, 19200, 38400, 57600, 115200];

// Serial over LAN: the switch, and the port and speed while it is on.
const SerialConsoleRows = ({
  status,
  switching,
  disabled,
  onChange
}: {
  status: BmcStatus;
  switching?: Immediate;
  disabled: boolean;
  onChange: (patch: Partial<Pick<BmcSettings, Immediate>>) => void;
}) => {
  const { t } = useTranslation('translation', { keyPrefix: 'settings.bmc' });
  const [ports, setPorts] = useState<SerialPort[]>([]);
  useEffect(() => {
    if (!status.sol) return;
    const read = () =>
      getSerialPorts()
        .then((response) => {
          if (response.code === 0) setPorts(response.data.ports);
        })
        // Not known: the ports stay choosable, and the console says when its port is taken.
        .catch(() => undefined);
    void read();
    return pollWhileVisible(() => void read(), 5000);
  }, [status.sol]);
  return (
    <>
      <SettingRow label={t('sol')} description={t('solHint')} htmlFor="bmc-sol">
        <Switch
          id="bmc-sol"
          aria-describedby="bmc-sol-description"
          checked={status.sol}
          loading={switching === 'sol'}
          disabled={disabled}
          onChange={(sol) => onChange({ sol })}
        />
      </SettingRow>
      {status.sol && (
        <>
          <SettingRow
            label={t('solPort')}
            description={t('solPortHint', { usb: usbSerialPort })}
            htmlFor="bmc-sol-port"
          >
            <Select
              id="bmc-sol-port"
              className="w-64"
              value={status.solPort}
              loading={switching === 'solPort'}
              disabled={disabled}
              onChange={(solPort) => onChange({ solPort })}
              optionLabelProp="title"
              options={portOptions(ports, status.solPort, consoleOwners, [usbSerialPort]).map(
                (option) => ({
                  value: option.value,
                  title: portLabel(option.value),
                  disabled: option.busy,
                  label: <PortOptionLabel port={option.port} busy={option.busy} />
                })
              )}
            />
          </SettingRow>
          <SettingRow label={t('solBaud')} description={t('solBaudHint')} htmlFor="bmc-sol-baud">
            <Select
              id="bmc-sol-baud"
              className="w-64"
              value={status.solBaud}
              loading={switching === 'solBaud'}
              disabled={disabled}
              onChange={(solBaud) => onChange({ solBaud })}
              options={solSpeeds.map((value) => ({ value, label: value }))}
            />
          </SettingRow>
        </>
      )}
    </>
  );
};

// What the running IPMI daemon reports, refreshed with the page's 5 s poll.
const IpmiDaemonSection = ({ daemon, sol }: { daemon: IpmiDaemonStatus; sol: boolean }) => {
  const { t: root } = useTranslation();
  const { t, i18n } = useTranslation('translation', { keyPrefix: 'settings.bmc' });
  const preferences = useAtomValue(timePreferencesAtom);
  const rows: [string, string][] = [
    [t('ipmiPort'), String(daemon.port)],
    [t('ipmiSessions'), String(daemon.sessions)],
    [t('ipmiLockedOut'), String(daemon.lockedOut)],
    [
      t('ipmiLastCommand'),
      daemon.lastCommand && daemon.lastCommandAt
        ? `${daemon.lastCommand}, ${formatDeviceTime(Date.parse(daemon.lastCommandAt), preferences, i18n.language, true)}`
        : t('ipmiNoCommand')
    ]
  ];
  if (sol)
    rows.push([
      t('solStatus'),
      daemon.solClient ? t('solOpen', { client: daemon.solClient }) : t('solIdle')
    ]);
  if (sol && daemon.solError) rows.push([t('solLastError'), serverMessage(root, daemon.solError)]);
  return (
    <SettingsSection title={t('ipmiStatus')} description={t('ipmiStatusHint')}>
      <dl className="m-0 grid grid-cols-[auto_1fr] gap-x-6 gap-y-2 text-sm">
        {rows.map(([label, value]) => (
          <div key={label} className="contents">
            <dt className="text-fg-muted">{label}</dt>
            <dd className="m-0 break-words">{value}</dd>
          </div>
        ))}
      </dl>
    </SettingsSection>
  );
};

// Services > Redfish and IPMI: both are part of NanoKVM OS and off by
// default; one tab each, and below them the BMC account for both, with the
// power options and the IPMI port under Advanced. The settings in the tabs
// apply at once; Save is for the account.
export const BmcSettingsPage = () => {
  const { t } = useTranslation('translation', { keyPrefix: 'settings.bmc' });
  const [activeTab, setActiveTab] = useAtom(bmcTabAtom);
  const [status, setStatus] = useState<BmcStatus>();
  // Reading the status and the last switch or save fail apart: the 5 s poll
  // must not hide why a change was refused.
  const [loadError, setLoadError] = useState('');
  const [actionError, setActionError] = useState('');
  const [busy, setBusy] = useState(false);
  const [switching, setSwitching] = useState<Immediate>();
  const [showValidationErrors, setShowValidationErrors] = useState(false);
  const [form] = Form.useForm<BmcSettings>();
  const dirty = useRef(false);
  const mounted = useRef(false);
  const operation = useRef(false);
  const edits = useRef(0);
  const generation = useRef(0);
  const reading = useRef(false);
  const stored = useRef<BmcStatus | undefined>(undefined);
  const invalidateReads = useCallback(() => {
    generation.current++;
    reading.current = false;
  }, []);
  const ipmi = Form.useWatch('ipmi', form);
  const redfish = Form.useWatch('redfish', form);

  const show = useCallback(
    (next: BmcStatus) => {
      stored.current = next;
      setStatus(next);
      if (!dirty.current) {
        form.setFieldsValue({ ...next, holdSeconds: next.holdSeconds || undefined, password: '' });
      } else if (next.passwordSet) {
        // Account edits stay local; switches still track the applied settings.
        form.setFieldsValue({ redfish: next.redfish, ipmi: next.ipmi });
      }
    },
    [form]
  );

  const refresh = useCallback(
    async (afterMutation = false) => {
      if (!mounted.current || reading.current || (operation.current && !afterMutation)) return;
      const request = ++generation.current;
      reading.current = true;
      try {
        const response = await getBmcStatus();
        if (!mounted.current || request !== generation.current) return;
        if (response.code !== 0) throw new Error(response.msg);
        show(response.data);
        setLoadError('');
      } catch {
        if (mounted.current && request === generation.current) setLoadError(t('failed'));
      } finally {
        if (request === generation.current) reading.current = false;
      }
    },
    [show, t]
  );

  const begin = () => {
    if (operation.current) return false;
    operation.current = true;
    // A read begun before this write must never restore the previous config.
    invalidateReads();
    return true;
  };

  useEffect(() => {
    mounted.current = true;
    void refresh();
    const stop = pollWhileVisible(() => void refresh(), 5000);
    return () => {
      mounted.current = false;
      invalidateReads();
      stop();
    };
  }, [refresh, invalidateReads]);

  const save = async (values: BmcSettings) => {
    const previous = stored.current;
    if (!previous || !begin()) return;
    const submittedEdit = edits.current;
    const settings = {
      ...storedSettings(previous),
      ...values,
      ipmi: Boolean(values.ipmi),
      ipmiPort: values.ipmiPort ?? previous.ipmiPort,
      holdSeconds: values.holdSeconds || 0,
      powerLedConnected: values.powerLedConnected !== false,
      virtualMedia: values.virtualMedia === true,
      password: values.password ?? ''
    };
    setBusy(true);
    try {
      const response = await configureBmc(settings);
      if (!mounted.current) return;
      if (response.code !== 0) throw new Error(response.msg);
      if (edits.current === submittedEdit) dirty.current = false;
      if (form.getFieldValue('password') === values.password) form.setFieldValue('password', '');
      const { password, ...applied } = settings;
      show({ ...previous, ...applied, passwordSet: previous.passwordSet || !!password });
      setShowValidationErrors(false);
      void message.success(t('saved'));
      setActionError('');
    } catch (err) {
      if (mounted.current) setActionError(err instanceof Error ? err.message : t('failed'));
    } finally {
      await refresh(true);
      operation.current = false;
      if (mounted.current) setBusy(false);
    }
  };

  // Applies one setting at once with the stored account, not with fields being
  // edited.
  const change = async (patch: Partial<Pick<BmcSettings, Immediate>>) => {
    const previous = stored.current;
    if (!previous || !begin()) return;
    const key = Object.keys(patch)[0] as Immediate;
    setSwitching(key);
    try {
      const response = await configureBmc({ ...storedSettings(previous), ...patch });
      if (!mounted.current) return;
      if (response.code !== 0) throw new Error(response.msg);
      show({ ...previous, ...patch });
      setActionError('');
    } catch (err) {
      if (mounted.current) {
        form.setFieldsValue({ redfish: previous.redfish, ipmi: previous.ipmi });
        setActionError(err instanceof Error ? err.message : t('failed'));
      }
    } finally {
      await refresh(true);
      operation.current = false;
      if (mounted.current) setSwitching(undefined);
    }
  };

  // Turning a protocol on needs a stored password: until the account is saved
  // the switch stays on the page and Save turns it on.
  const toggle = (key: 'redfish' | 'ipmi', on: boolean) => {
    const previous = stored.current;
    if (!previous) return;
    if (operation.current) {
      form.setFieldValue(key, previous[key]);
      return;
    }
    if (!previous.passwordSet || on === previous[key]) {
      dirty.current = true;
      edits.current++;
      return;
    }
    void change({ [key]: on });
  };

  // The page has no <form> element (see below): Enter submits by hand.
  const submit = () => form.submit();

  if (!status)
    return loadError ? <Alert type="error" title={loadError} showIcon /> : <PageLoading />;
  // The account and the power options serve Redfish and IPMI: without
  // either they configure nothing. Hidden, not unmounted, so a save keeps them.
  const shared = Boolean(redfish) || Boolean(ipmi);
  // A switch turned on before there is a password: it waits for Save.
  const waiting =
    !status.passwordSet &&
    ((Boolean(redfish) && !status.redfish) || (Boolean(ipmi) && !status.ipmi));

  return (
    <div className="space-y-6">
      <p className="text-fg-muted m-0 text-sm">{t('description')}</p>
      {loadError && <Alert type="error" title={loadError} showIcon />}
      {actionError && <Alert type="error" title={actionError} showIcon />}
      {/* No <form> element: Enter in a field submits through submit(). */}
      <Form
        form={form}
        component={false}
        layout="vertical"
        onValuesChange={(changed: Partial<BmcSettings>) => {
          // The switches apply on their own (toggle); the poll may update them.
          if (Object.keys(changed).some((key) => key !== 'redfish' && key !== 'ipmi')) {
            dirty.current = true;
            edits.current++;
          }
        }}
        onFinish={(values) => void save(values)}
        onFinishFailed={() => setShowValidationErrors(true)}
      >
        <Tabs
          activeKey={activeTab}
          onChange={setActiveTab}
          items={[
            {
              key: 'redfish',
              label: t('redfish'),
              // Rendered while hidden: a save sends the fields of every tab.
              forceRender: true,
              children: (
                <div className="space-y-4">
                  <SettingRow
                    label={t('redfishEnable')}
                    description={t('redfishHint', { host: window.location.host })}
                    htmlFor="bmc-redfish"
                  >
                    <Form.Item name="redfish" valuePropName="checked" noStyle>
                      <Switch
                        id="bmc-redfish"
                        aria-describedby="bmc-redfish-description"
                        loading={switching === 'redfish'}
                        disabled={busy || !!switching}
                        onChange={(on) => toggle('redfish', on)}
                      />
                    </Form.Item>
                  </SettingRow>
                  {status.redfish && (
                    <SettingRow
                      label={t('discovery')}
                      description={t('discoveryHint')}
                      htmlFor="bmc-discovery"
                    >
                      <Switch
                        id="bmc-discovery"
                        aria-describedby="bmc-discovery-description"
                        checked={status.discovery}
                        loading={switching === 'discovery'}
                        disabled={busy || !!switching}
                        onChange={(discovery) => void change({ discovery })}
                      />
                    </SettingRow>
                  )}
                </div>
              )
            },
            {
              key: 'ipmi',
              label: t('ipmi'),
              forceRender: true,
              children: (
                <div className="space-y-4">
                  <StatusBadge tone={status.ipmiRunning ? 'success' : 'neutral'}>
                    {status.ipmiRunning ? t('running') : t('stopped')}
                  </StatusBadge>
                  <SettingRow
                    label={t('ipmiEnable')}
                    description={t('ipmiHint')}
                    htmlFor="bmc-ipmi"
                  >
                    <Form.Item name="ipmi" valuePropName="checked" noStyle>
                      <Switch
                        id="bmc-ipmi"
                        aria-describedby="bmc-ipmi-description"
                        loading={switching === 'ipmi'}
                        disabled={busy || !!switching}
                        onChange={(on) => toggle('ipmi', on)}
                      />
                    </Form.Item>
                  </SettingRow>
                  {ipmi && <Alert type="warning" title={t('ipmiWarning')} showIcon />}
                  {status.ipmi && (
                    <SerialConsoleRows
                      status={status}
                      switching={switching}
                      disabled={busy || !!switching}
                      onChange={(patch) => void change(patch)}
                    />
                  )}
                  {/* The badge above already says when it is stopped. */}
                  {status.ipmiRunning && status.ipmiDaemon && (
                    <IpmiDaemonSection daemon={status.ipmiDaemon} sol={status.sol} />
                  )}
                </div>
              )
            }
          ]}
        />
        <div className="space-y-6">
          {waiting && <Alert type="info" title={t('accountFirst')} showIcon />}
          {!shared && !showValidationErrors && (
            <p className="text-fg-muted m-0 text-sm">{t('sharedOff')}</p>
          )}
          {/* A rejected draft must stay editable even after Redfish is switched off. */}
          <div hidden={!shared && !showValidationErrors}>
            <SettingsSection title={t('account')} description={t('accountHint')}>
              <Form.Item
                name="username"
                label={t('username')}
                rules={[
                  { required: true, pattern: /^[A-Za-z0-9._-]{1,16}$/, message: t('usernameRule') }
                ]}
              >
                <Input autoComplete="off" maxLength={16} onPressEnter={submit} />
              </Form.Item>
              <Form.Item
                name="password"
                label={t('password')}
                extra={status.passwordSet ? t('passwordKeep') : t('passwordRule')}
                rules={[
                  { min: 8, message: t('passwordRule') },
                  { max: 20, message: t('passwordRule') }
                ]}
              >
                <Input.Password autoComplete="new-password" maxLength={20} onPressEnter={submit} />
              </Form.Item>
              {/* Rendered while folded: a save sends these fields too. */}
              <Panel flush className="overflow-hidden">
                <details className="group">
                  <summary className="text-fg-muted hover:text-fg flex cursor-pointer list-none items-center justify-between gap-3 px-4 py-3 text-sm [&::-webkit-details-marker]:hidden">
                    <span>{t('advanced')}</span>
                    <ChevronDownIcon
                      size={16}
                      className="transition-transform group-open:rotate-180"
                    />
                  </summary>
                  <div className="px-4 pb-1">
                    <Form.Item name="holdSeconds" label={t('holdSeconds')} extra={t('holdHint')}>
                      <InputNumber
                        min={1}
                        max={30}
                        placeholder={t('holdDefault')}
                        onPressEnter={submit}
                      />
                    </Form.Item>
                    <Form.Item
                      name="powerLedConnected"
                      label={t('powerLed')}
                      valuePropName="checked"
                      extra={t('powerLedHint')}
                    >
                      <Switch />
                    </Form.Item>
                    <Form.Item
                      name="virtualMedia"
                      label={t('virtualMedia')}
                      valuePropName="checked"
                      extra={t('virtualMediaHint')}
                    >
                      <Switch />
                    </Form.Item>
                    <Form.Item name="ipmiPort" label={t('ipmiPort')}>
                      <InputNumber min={1} max={65535} onPressEnter={submit} />
                    </Form.Item>
                  </div>
                </details>
              </Panel>
              <Button type="primary" loading={busy} disabled={busy || !!switching} onClick={submit}>
                {t('save')}
              </Button>
            </SettingsSection>
          </div>
        </div>
      </Form>
    </div>
  );
};
