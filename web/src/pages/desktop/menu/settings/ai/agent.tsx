import { useEffect, useState } from 'react';
import { Button, Input, message } from 'antd';
import { useAtom } from 'jotai';
import {
  BookOpenIcon,
  ChevronDownIcon,
  KeyRoundIcon,
  LinkIcon,
  MessageSquareIcon
} from 'lucide-react';
import { useTranslation } from 'react-i18next';

import { getAgentModelConfig, getRuntimeStatus, setAgentModelConfig } from '@/api/agent.ts';
import { modelConfigComplete, modelProviderAllowsEmptyApiKey } from '@/lib/agent-model.ts';
import { modelNeedsApiBase } from '@/lib/model-catalog.ts';
import { agentRuntimeStatusAtom, type AgentRuntimeStatus } from '@/jotai/agent.ts';
import { Panel, SettingRow, StatusBadge } from '@/components/ui/settings.tsx';
import { ModelNameInput, ModelProviderSelect } from '@/pages/desktop/agent/model-picker.tsx';

import { AgentInstall } from './agent-install';

const replyText = (rsp: { msg?: string; message?: string }) => rsp.message || rsp.msg || '';

// Settings > AI > ZeroClaw: the model the agent talks to, the same settings as the chat panel's menu.
// The server sends the model and API base back, never the key: an empty key field keeps the stored one
// while the provider and the API base's server stay.
export const AgentSettingsPage = ({ onOpenChat }: { onOpenChat: () => void }) => {
  const { t } = useTranslation();
  const [status, setStatus] = useAtom(agentRuntimeStatusAtom);
  const [model, setModel] = useState('');
  const [apiKey, setApiKey] = useState('');
  const [apiBase, setApiBase] = useState('');
  const [saving, setSaving] = useState(false);
  const [keySet, setKeySet] = useState(false);

  useEffect(() => {
    let active = true;
    getRuntimeStatus()
      .then((rsp) => {
        if (active && rsp.code === 0) setStatus(rsp.data);
      })
      .catch(() => {});
    getAgentModelConfig()
      .then((rsp) => {
        if (!active || rsp.code !== 0) return;
        setKeySet(rsp.data.key_set === true);
        setModel(rsp.data.model);
        setApiBase(rsp.data.api_base);
      })
      .catch(() => {});
    return () => {
      active = false;
    };
  }, [setStatus]);

  async function saveModel() {
    if (!modelConfigComplete(model, apiKey, keySet)) {
      message.error(
        t(
          modelProviderAllowsEmptyApiKey(model)
            ? 'picoclaw.model.invalidNoKey'
            : 'picoclaw.model.invalid'
        )
      );
      return;
    }
    setSaving(true);
    try {
      const rsp = await setAgentModelConfig({
        model: model.trim(),
        api_base: apiBase.trim(),
        api_key: apiKey.trim()
      });
      if (rsp.code !== 0) throw new Error(replyText(rsp) || t('picoclaw.model.saveFailed'));
      if (rsp.data?.status) setStatus(rsp.data.status as AgentRuntimeStatus);
      setApiKey('');
      setKeySet(rsp.data?.key_set === true);
      message.success(t('picoclaw.model.saved'));
    } catch (error) {
      message.error(error instanceof Error ? error.message : t('picoclaw.model.saveFailed'));
    } finally {
      setSaving(false);
    }
  }

  if (status && !status.installed) {
    return <AgentInstall status={status} onStatus={setStatus} />;
  }

  const keyOptional = modelProviderAllowsEmptyApiKey(model);
  return (
    <div className="space-y-6">
      <Panel className="space-y-4">
        <SettingRow
          label={t('settings.ai.picoclaw.model')}
          description={
            status?.model_configured ? (
              <StatusBadge tone="success">{status.model_name || '—'}</StatusBadge>
            ) : (
              <StatusBadge tone="warning">{t('settings.ai.picoclaw.noModel')}</StatusBadge>
            )
          }
        >
          <Button
            icon={<MessageSquareIcon size={14} />}
            disabled={!status?.model_configured}
            onClick={onOpenChat}
          >
            {t('settings.ai.picoclaw.openChat')}
          </Button>
        </SettingRow>
      </Panel>

      {/* Open while no model is configured; afterwards changing it is rare. */}
      <Panel flush className="overflow-hidden">
        <details className="group" open={!status?.model_configured}>
          <summary className="text-fg-muted hover:text-fg flex cursor-pointer list-none items-center justify-between gap-3 px-4 py-3 text-sm [&::-webkit-details-marker]:hidden">
            <span>{t('settings.ai.picoclaw.changeModel')}</span>
            <ChevronDownIcon size={16} className="transition-transform group-open:rotate-180" />
          </summary>
          <div className="space-y-4 px-4 pb-4">
            <div className="flex flex-wrap items-center justify-between gap-2">
              <p className="text-fg-muted m-0 text-xs">
                {t('settings.ai.picoclaw.changeModelDescription')}
              </p>
              <Button
                type="link"
                size="small"
                icon={<BookOpenIcon size={14} />}
                href="https://docs.zeroclaw.com/master/en/providers/catalog.html"
                target="_blank"
                rel="noreferrer"
              >
                {t('picoclaw.model.docsTitle')}
              </Button>
            </div>
            <SettingRow label={t('picoclaw.model.provider')} htmlFor="agent-provider" stacked>
              <ModelProviderSelect id="agent-provider" identifier={model} onChange={setModel} />
            </SettingRow>
            <SettingRow label={t('picoclaw.model.modelName')} htmlFor="agent-model" stacked>
              <ModelNameInput id="agent-model" identifier={model} onChange={setModel} />
            </SettingRow>
            <SettingRow label={t('picoclaw.model.apiKey')} htmlFor="agent-key" stacked>
              <Input.Password
                id="agent-key"
                prefix={<KeyRoundIcon size={14} />}
                autoComplete="off"
                placeholder={t(
                  keySet
                    ? 'picoclaw.model.apiKeyKeepPlaceholder'
                    : keyOptional
                      ? 'picoclaw.model.apiKeyOptionalPlaceholder'
                      : 'picoclaw.model.apiKeyPlaceholder'
                )}
                value={apiKey}
                onChange={(e) => setApiKey(e.target.value)}
              />
            </SettingRow>
            <SettingRow label={t('picoclaw.model.apiBase')} htmlFor="agent-base" stacked>
              <Input
                id="agent-base"
                prefix={<LinkIcon size={14} />}
                placeholder={t(
                  modelNeedsApiBase(model)
                    ? 'picoclaw.model.apiBaseRequiredPlaceholder'
                    : 'picoclaw.model.apiBasePlaceholder'
                )}
                value={apiBase}
                onChange={(e) => setApiBase(e.target.value)}
              />
            </SettingRow>
            <div className="flex justify-end">
              <Button type="primary" loading={saving} onClick={() => void saveModel()}>
                {t(saving ? 'picoclaw.model.saving' : 'picoclaw.model.save')}
              </Button>
            </div>
          </div>
        </details>
      </Panel>
    </div>
  );
};
