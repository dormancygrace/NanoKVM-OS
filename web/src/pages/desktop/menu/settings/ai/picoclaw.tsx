import { useEffect, useState } from 'react';
import { Button, Input, message, Switch } from 'antd';
import { useAtom } from 'jotai';
import {
  BookOpenIcon,
  ChevronDownIcon,
  CpuIcon,
  KeyRoundIcon,
  LinkIcon,
  MessageSquareIcon
} from 'lucide-react';
import { useTranslation } from 'react-i18next';

import {
  getPicoclawModelConfig,
  getRuntimeStatus,
  setPicoclawHostTools,
  setPicoclawModelConfig
} from '@/api/picoclaw.ts';
import { modelConfigComplete, modelProviderAllowsEmptyApiKey } from '@/lib/picoclaw-model.ts';
import { picoclawRuntimeStatusAtom, type PicoclawRuntimeStatus } from '@/jotai/picoclaw.ts';
import { confirmAction } from '@/components/ui/confirm.ts';
import { Panel, SettingRow, StatusBadge } from '@/components/ui/settings.tsx';

import { PicoclawInstall } from './picoclaw-install';

const replyText = (rsp: { msg?: string; message?: string }) => rsp.message || rsp.msg || '';

// Settings > AI > PicoClaw: the model the agent talks to and its tools on the
// NanoKVM, the same settings as the chat panel's menu. The form shows the saved
// model and API base; the key is never sent back, and an empty key field keeps it.
export const PicoclawSettingsPage = ({ onOpenChat }: { onOpenChat: () => void }) => {
  const { t } = useTranslation();
  const [status, setStatus] = useAtom(picoclawRuntimeStatusAtom);
  const [model, setModel] = useState('');
  const [apiKey, setApiKey] = useState('');
  const [apiBase, setApiBase] = useState('');
  const [keySet, setKeySet] = useState(false);
  const [saving, setSaving] = useState(false);
  const [savingTools, setSavingTools] = useState(false);

  useEffect(() => {
    let active = true;
    getRuntimeStatus()
      .then((rsp) => {
        if (active && rsp.code === 0) setStatus(rsp.data);
      })
      .catch(() => {});
    return () => {
      active = false;
    };
  }, [setStatus]);

  useEffect(() => {
    let active = true;
    getPicoclawModelConfig()
      .then((rsp) => {
        if (!active || rsp.code !== 0) return;
        setKeySet(rsp.data.key_set === true);
        setModel((current) => current || rsp.data.model || '');
        setApiBase((current) => current || rsp.data.api_base || '');
      })
      .catch(() => {});
    return () => {
      active = false;
    };
  }, []);

  async function saveModel() {
    if (!modelConfigComplete(model, apiBase, apiKey, keySet)) {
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
      const rsp = await setPicoclawModelConfig({
        model: model.trim(),
        api_base: apiBase.trim(),
        api_key: apiKey.trim()
      });
      if (rsp.code !== 0) throw new Error(replyText(rsp) || t('picoclaw.model.saveFailed'));
      if (rsp.data?.status) setStatus(rsp.data.status as PicoclawRuntimeStatus);
      if (apiKey.trim()) setKeySet(true);
      setApiKey('');
      message.success(t('picoclaw.model.saved'));
    } catch (error) {
      message.error(error instanceof Error ? error.message : t('picoclaw.model.saveFailed'));
    } finally {
      setSaving(false);
    }
  }

  async function changeTools(enabled: boolean) {
    if (enabled) {
      // Cancel is focused: Enter must not hand the host's shell to the agent.
      const confirmed = await confirmAction({
        title: t('picoclaw.model.hostTools'),
        content: t('picoclaw.model.hostToolsWarning'),
        okText: t('picoclaw.model.hostToolsEnable'),
        cancelText: t('picoclaw.cancel'),
        danger: true,
        safeDefault: true
      });
      if (!confirmed) return;
    }
    setSavingTools(true);
    try {
      const rsp = await setPicoclawHostTools(enabled);
      if (rsp.code !== 0) throw new Error(replyText(rsp) || t('picoclaw.model.hostToolsFailed'));
      if (rsp.data?.status) setStatus(rsp.data.status as PicoclawRuntimeStatus);
    } catch (error) {
      message.error(error instanceof Error ? error.message : t('picoclaw.model.hostToolsFailed'));
    } finally {
      setSavingTools(false);
    }
  }

  if (status && !status.installed) {
    return <PicoclawInstall status={status} onStatus={setStatus} />;
  }

  const hostTools = status?.runtime_intent?.host_tools ?? false;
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
                icon={<BookOpenIcon size={13} />}
                href="https://docs.picoclaw.io/docs/configuration/model-list/#supported-vendors-and-protocols"
                target="_blank"
                rel="noreferrer"
              >
                {t('picoclaw.model.docsTitle')}
              </Button>
            </div>
            <SettingRow
              label={t('picoclaw.model.modelIdentifier')}
              htmlFor="picoclaw-model"
              stacked
            >
              <Input
                id="picoclaw-model"
                prefix={<CpuIcon size={13} />}
                placeholder={status?.model_name || t('picoclaw.model.modelIdentifierPlaceholder')}
                value={model}
                onChange={(e) => setModel(e.target.value)}
              />
            </SettingRow>
            <SettingRow label={t('picoclaw.model.apiKey')} htmlFor="picoclaw-key" stacked>
              <Input.Password
                id="picoclaw-key"
                prefix={<KeyRoundIcon size={13} />}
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
            <SettingRow label={t('picoclaw.model.apiBase')} htmlFor="picoclaw-base" stacked>
              <Input
                id="picoclaw-base"
                prefix={<LinkIcon size={13} />}
                placeholder={t('picoclaw.model.apiBasePlaceholder')}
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

      <Panel className="space-y-3">
        <SettingRow
          label={t('picoclaw.model.hostTools')}
          description={t('picoclaw.model.hostToolsHint')}
          htmlFor="picoclaw-host-tools"
        >
          <Switch
            id="picoclaw-host-tools"
            aria-describedby="picoclaw-host-tools-description"
            checked={hostTools}
            loading={savingTools}
            disabled={!status || savingTools}
            onChange={(checked) => void changeTools(checked)}
          />
        </SettingRow>
      </Panel>
    </div>
  );
};
