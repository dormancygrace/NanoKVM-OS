import { useCallback, useEffect, useState } from 'react';
import { Alert, Button, Input, InputNumber, message, Modal, Select, Skeleton, Switch } from 'antd';
import { ArrowDown, ArrowUp } from 'lucide-react';
import { useTranslation } from 'react-i18next';

import {
  activateFirewall,
  getActiveFirewallRules,
  getFirewall,
  getFirewallServices,
  stageFirewall,
  type FilterRule,
  type FirewallConfig,
  type FirewallManagement,
  type FirewallServiceRule
} from '@/api/network.ts';
import { networkTrialDone, pendingNetworkTrial, startNetworkTrial } from '@/lib/network-trial.ts';
import { showRequestError } from '@/lib/show-request-error.ts';
import { SettingsSection } from '@/components/ui/settings.tsx';

const chains = ['input', 'forward', 'output'] as const;
const actions = ['accept', 'drop'] as const;
const protocols = ['any', 'tcp', 'udp'] as const;
const options = (values: readonly string[]) => values.map((value) => ({ value, label: value }));

export const Firewall = () => {
  const { t } = useTranslation();
  const [config, setConfig] = useState<FirewallConfig>();
  const [peer, setPeer] = useState('');
  const [sourceText, setSourceText] = useState('');
  const [services, setServices] = useState<{
    rules: FirewallServiceRule[];
    sources: string[];
    failed: boolean;
  }>();
  const [servicesFailed, setServicesFailed] = useState(false);
  const [management, setManagement] = useState<FirewallManagement | null>(null);
  const [recovery, setRecovery] = useState(false);
  const [loading, setLoading] = useState(true);
  const [testing, setTesting] = useState(() => !!pendingNetworkTrial());
  const [saving, setSaving] = useState(false);
  const [error, setError] = useState('');
  const [edit, setEdit] = useState<{ index: number; rule: FilterRule }>();
  const [activeOpen, setActiveOpen] = useState(false);
  const [activeRules, setActiveRules] = useState<string | null>();
  const [activeLoading, setActiveLoading] = useState(false);
  const label = (key: string) => t('firewall.' + key);

  const load = useCallback(async () => {
    setConfig(undefined);
    setEdit(undefined);
    setError('');
    setLoading(true);
    try {
      const rsp = await getFirewall();
      if (rsp.code !== 0) {
        setError(rsp.msg);
        return;
      }
      setConfig(rsp.data.config);
      setSourceText(rsp.data.config.serviceSources.join('\n'));
      setPeer(rsp.data.peer);
      setManagement(rsp.data.management);
      setRecovery(rsp.data.recovery);
    } catch (cause) {
      showRequestError(cause, 'firewall.loadFailed');
    } finally {
      setLoading(false);
    }
  }, []);

  useEffect(() => {
    void load();
  }, [load]);

  useEffect(() => {
    if (!testing) return;
    const settled = () => {
      setTesting(false);
      void load();
    };
    window.addEventListener(networkTrialDone, settled);
    return () => window.removeEventListener(networkTrialDone, settled);
  }, [load, testing]);

  useEffect(() => {
    let stopped = false;
    let timer: ReturnType<typeof setTimeout>;
    async function poll() {
      try {
        const rsp = await getFirewallServices();
        if (stopped) return;
        if (rsp.code === 0) setServices(rsp.data);
        setServicesFailed(rsp.code !== 0);
      } catch {
        if (!stopped) setServicesFailed(true);
      } finally {
        if (!stopped) timer = setTimeout(() => void poll(), 3000);
      }
    }
    void poll();
    return () => {
      stopped = true;
      clearTimeout(timer);
    };
  }, []);

  const busy = saving || testing || recovery;

  async function apply() {
    if (!config || busy) return;
    setSaving(true);
    setError('');
    try {
      const rsp = await stageFirewall({
        ...config,
        serviceSources: sourceText.split(/\s+/).filter(Boolean)
      });
      if (rsp.code !== 0) {
        setError(rsp.msg);
        return;
      }
      setTesting(true);
      startNetworkTrial(rsp.data.trial);
      // The candidate may cut this request off; the network probe reports the
      // final outcome independently of the apply response.
      void activateFirewall(rsp.data.trial.token)
        .then((result) => {
          if (result.code !== 0) void message.error(result.msg);
        })
        .catch(() => {});
    } catch (cause) {
      showRequestError(cause, 'firewall.applyFailed');
    } finally {
      setSaving(false);
    }
  }

  async function showActiveRules() {
    setActiveOpen(true);
    setActiveRules(undefined);
    setActiveLoading(true);
    try {
      const rsp = await getActiveFirewallRules();
      if (rsp.code === 0) setActiveRules(rsp.data.rules);
    } catch (cause) {
      showRequestError(cause, 'firewall.activeFailed');
    } finally {
      setActiveLoading(false);
    }
  }

  const managementRule: FilterRule | undefined = management
    ? {
        ...management,
        chain: 'input',
        action: 'accept',
        protocol: 'tcp',
        destination: '',
        interface: '',
        enabled: true
      }
    : undefined;
  const managementIndex =
    config && managementRule
      ? config.rules.findIndex(
          (rule) =>
            rule.enabled &&
            rule.chain === 'input' &&
            rule.action === 'accept' &&
            rule.protocol === 'tcp' &&
            rule.source === managementRule.source &&
            rule.port === managementRule.port &&
            !rule.destination &&
            !rule.interface
        )
      : -1;

  function move(index: number, step: number) {
    if (!config) return;
    const rules = [...config.rules];
    [rules[index], rules[index + step]] = [rules[index + step], rules[index]];
    setConfig({ ...config, rules });
  }

  function patchRule(patch: Partial<FilterRule>) {
    setEdit((current) => current && { ...current, rule: { ...current.rule, ...patch } });
  }

  function saveRule() {
    if (!config || !edit) return;
    const rules = [...config.rules];
    rules[edit.index] = {
      ...edit.rule,
      source: edit.rule.source.trim(),
      destination: edit.rule.destination.trim(),
      interface: edit.rule.interface.trim()
    };
    setConfig({ ...config, rules });
    setEdit(undefined);
  }

  return (
    <>
      <SettingsSection
        title={label('filterRules')}
        description={label('description')}
        actions={
          <Button disabled={activeLoading} onClick={() => void showActiveRules()}>
            {label('activeRules')}
          </Button>
        }
      >
        <div className="space-y-4">
          {loading && <Skeleton active />}
          {(error || (!loading && !config)) && (
            <Alert type="error" showIcon title={error || label('loadFailed')} />
          )}
          {recovery && <Alert type="warning" showIcon title={label('recovery')} />}
          {!config && !loading && <Button onClick={() => void load()}>{label('reload')}</Button>}
          {config && (
            <>
              <div className="flex flex-wrap items-center justify-between gap-3">
                <label className="flex items-center gap-2">
                  <Switch
                    checked={config.enabled}
                    disabled={busy}
                    onChange={(enabled) => setConfig({ ...config, enabled })}
                  />
                  {label('enabled')}
                </label>
                <span className="text-fg-muted text-sm">
                  {t('firewall.peer', { peer: peer || '—' })}
                </span>
                <Button
                  disabled={busy || config.rules.length >= 128}
                  onClick={() =>
                    setEdit({
                      index: config.rules.length,
                      rule: {
                        chain: 'input',
                        action: 'accept',
                        protocol: 'any',
                        source: peer,
                        destination: '',
                        interface: '',
                        port: 0,
                        enabled: true
                      }
                    })
                  }
                >
                  {label('add')}
                </Button>
              </div>
              {managementRule && (
                <div>
                  <Button
                    disabled={
                      busy ||
                      managementIndex === 0 ||
                      (managementIndex < 0 && config.rules.length >= 128)
                    }
                    onClick={() =>
                      setConfig({
                        ...config,
                        rules: [
                          managementRule,
                          ...config.rules.filter((_, index) => index !== managementIndex)
                        ]
                      })
                    }
                  >
                    {label('allowManagement')}
                  </Button>
                  <p className="text-fg-muted mt-1 text-xs">
                    {t('firewall.allowManagementHint', {
                      peer: managementRule.source,
                      port: managementRule.port
                    })}
                  </p>
                </div>
              )}
              {config.enabled && (
                <Alert type="info" showIcon title={label('policy')} description={label('trial')} />
              )}
              <div className="overflow-x-auto">
                <table className="w-full text-left text-sm">
                  <thead>
                    <tr className="border-line text-fg-muted border-b">
                      {[
                        'chain',
                        'action',
                        'source',
                        'destination',
                        'protocol',
                        'port',
                        'interface'
                      ].map((key) => (
                        <th key={key} scope="col" className="p-2 font-medium">
                          {label(key)}
                        </th>
                      ))}
                      <th scope="col" className="p-2 font-medium">
                        {label('ruleActions')}
                      </th>
                    </tr>
                  </thead>
                  <tbody>
                    {config.rules.map((rule, index) => (
                      <tr
                        key={index}
                        className={
                          rule.enabled
                            ? 'border-line border-b'
                            : 'border-line text-fg-muted border-b'
                        }
                      >
                        <td className="p-2">{rule.chain}</td>
                        <td className="p-2">
                          {rule.action}
                          {!rule.enabled && (
                            <span className="block text-xs">{label('disabled')}</span>
                          )}
                        </td>
                        <td className="p-2 font-mono text-xs">{rule.source || '—'}</td>
                        <td className="p-2 font-mono text-xs">{rule.destination || '—'}</td>
                        <td className="p-2">{rule.protocol}</td>
                        <td className="p-2">{rule.port || '—'}</td>
                        <td className="p-2">{rule.interface || '—'}</td>
                        <td className="p-2">
                          <div className="flex items-center gap-1">
                            <Button
                              size="small"
                              disabled={busy || index === 0}
                              aria-label={label('up')}
                              icon={<ArrowUp size={14} />}
                              onClick={() => move(index, -1)}
                            />
                            <Button
                              size="small"
                              disabled={busy || index === config.rules.length - 1}
                              aria-label={label('down')}
                              icon={<ArrowDown size={14} />}
                              onClick={() => move(index, 1)}
                            />
                            <Button
                              size="small"
                              disabled={busy}
                              onClick={() => setEdit({ index, rule })}
                            >
                              {label('edit')}
                            </Button>
                          </div>
                        </td>
                      </tr>
                    ))}
                  </tbody>
                </table>
                {config.rules.length === 0 && (
                  <p className="text-fg-muted px-2 py-3 text-sm">{label('empty')}</p>
                )}
              </div>
              <SettingsSection title={label('automaticRules')} description={label('automaticHelp')}>
                <div className="space-y-3">
                  <label className="block text-sm">
                    {label('automaticSources')}
                    <Input.TextArea
                      className="mt-1"
                      rows={2}
                      spellCheck={false}
                      disabled={busy}
                      value={sourceText}
                      placeholder="192.168.10.0/24"
                      onChange={(event) => setSourceText(event.target.value)}
                    />
                  </label>
                  {management && (
                    <Button
                      disabled={busy || sourceText.split(/\s+/).includes(management.source)}
                      onClick={() =>
                        setSourceText(
                          [sourceText.trim(), management.source].filter(Boolean).join('\n')
                        )
                      }
                    >
                      {label('automaticAddClient')}
                    </Button>
                  )}
                  {(servicesFailed || services?.failed) && (
                    <Alert type="warning" showIcon title={label('automaticFailed')} />
                  )}
                  {services &&
                    !servicesFailed &&
                    (services.rules.length ? (
                      <div className="overflow-x-auto">
                        {services.sources.length > 0 && (
                          <p className="text-fg-muted text-xs">
                            {t('firewall.automaticActiveSources', {
                              sources: services.sources.join(', ')
                            })}
                          </p>
                        )}
                        <table className="w-full text-left text-sm">
                          <thead>
                            <tr className="border-line text-fg-muted border-b">
                              {['service', 'protocol', 'port', 'destination'].map((key) => (
                                <th key={key} scope="col" className="p-2 font-medium">
                                  {label(key)}
                                </th>
                              ))}
                            </tr>
                          </thead>
                          <tbody>
                            {services.rules.map((rule) => (
                              <tr className="border-line border-b" key={JSON.stringify(rule)}>
                                <td className="p-2">
                                  {t('firewall.services.' + rule.service)}
                                  {rule.sources.length > 0 && (
                                    <div className="text-fg-muted font-mono text-xs">
                                      {rule.sources.join(', ')}
                                    </div>
                                  )}
                                </td>
                                <td className="p-2">{rule.protocol}</td>
                                <td className="p-2">{rule.port}</td>
                                <td className="p-2 font-mono text-xs">
                                  {rule.destination || (rule.family === 4 ? '0.0.0.0/0' : '::/0')}
                                </td>
                              </tr>
                            ))}
                          </tbody>
                        </table>
                      </div>
                    ) : (
                      <p className="text-fg-muted text-sm">{label('automaticEmpty')}</p>
                    ))}
                </div>
              </SettingsSection>
              <div className="flex justify-end">
                <Button
                  type="primary"
                  loading={saving || testing}
                  disabled={busy}
                  onClick={() => void apply()}
                >
                  {label('apply')}
                </Button>
              </div>
            </>
          )}
        </div>
      </SettingsSection>
      <Modal
        title={label('activeRules')}
        open={activeOpen}
        width={760}
        loading={activeLoading}
        onCancel={() => setActiveOpen(false)}
        footer={
          <Button disabled={activeLoading} onClick={() => void showActiveRules()}>
            {label('reload')}
          </Button>
        }
      >
        {activeRules === undefined ? (
          <Alert type="error" showIcon title={label('activeFailed')} />
        ) : activeRules === null ? (
          <p>{label('activeEmpty')}</p>
        ) : (
          <pre className="max-h-[50dvh] overflow-auto font-mono text-xs leading-relaxed">
            {activeRules}
          </pre>
        )}
      </Modal>
      {edit && config && (
        <Modal
          title={label('rule')}
          open
          onCancel={() => setEdit(undefined)}
          onOk={saveRule}
          okText={label('save')}
          cancelText={t('auth.cancel')}
          footer={(_, { OkBtn, CancelBtn }) => (
            <div className="flex justify-between">
              <div>
                {edit.index < config.rules.length && (
                  <Button
                    danger
                    onClick={() => {
                      setConfig({
                        ...config,
                        rules: config.rules.filter((_, index) => index !== edit.index)
                      });
                      setEdit(undefined);
                    }}
                  >
                    {label('remove')}
                  </Button>
                )}
              </div>
              <div>
                <CancelBtn />
                <OkBtn />
              </div>
            </div>
          )}
        >
          <div className="grid grid-cols-2 gap-3">
            <label>
              {label('chain')}
              <Select
                className="w-full"
                aria-label={label('chain')}
                value={edit.rule.chain}
                options={options(chains)}
                onChange={(chain) => patchRule({ chain })}
              />
            </label>
            <label>
              {label('action')}
              <Select
                className="w-full"
                aria-label={label('action')}
                value={edit.rule.action}
                options={options(actions)}
                onChange={(action) => patchRule({ action })}
              />
            </label>
            <label>
              {label('source')}
              <Input
                value={edit.rule.source}
                spellCheck={false}
                placeholder={label('addressHint')}
                onChange={(event) => patchRule({ source: event.target.value })}
              />
            </label>
            <label>
              {label('destination')}
              <Input
                value={edit.rule.destination}
                spellCheck={false}
                placeholder={label('addressHint')}
                onChange={(event) => patchRule({ destination: event.target.value })}
              />
            </label>
            <label>
              {label('protocol')}
              <Select
                className="w-full"
                aria-label={label('protocol')}
                value={edit.rule.protocol}
                options={options(protocols)}
                onChange={(protocol) =>
                  patchRule({
                    protocol,
                    port: protocol === 'any' ? 0 : edit.rule.port
                  })
                }
              />
            </label>
            <label>
              {label('port')}
              <InputNumber
                className="w-full"
                min={1}
                max={65535}
                precision={0}
                value={edit.rule.port || null}
                disabled={edit.rule.protocol === 'any'}
                placeholder={label('any')}
                onChange={(port) => patchRule({ port: port ?? 0 })}
              />
            </label>
            <label>
              {label(edit.rule.chain === 'output' ? 'outInterface' : 'inInterface')}
              <Input
                value={edit.rule.interface}
                maxLength={15}
                placeholder={label('any')}
                spellCheck={false}
                onChange={(event) => patchRule({ interface: event.target.value })}
              />
            </label>
            <label className="flex items-end gap-2 pb-2">
              <Switch checked={edit.rule.enabled} onChange={(enabled) => patchRule({ enabled })} />
              {label('ruleEnabled')}
            </label>
          </div>
        </Modal>
      )}
    </>
  );
};
