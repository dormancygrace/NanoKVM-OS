import { useEffect } from 'react';
import { Alert, Button, Input, Switch } from 'antd';
import { useSetAtom } from 'jotai';
import {
  BookOpenIcon,
  CpuIcon,
  ExternalLinkIcon,
  KeyRoundIcon,
  LinkIcon,
  SaveIcon
} from 'lucide-react';
import { useTranslation } from 'react-i18next';

import { modelProviderAllowsEmptyApiKey } from '@/lib/picoclaw-model.ts';
import { keyboardLockAtom } from '@/jotai/keyboard.ts';

import { PICOCLAW_MODEL_CONFIG_KEYBOARD_LOCK_SOURCE } from './keyboard-lock.ts';

type SidebarModelConfigProps = {
  apiBase: string;
  apiKey: string;
  disabled?: boolean;
  isSaving: boolean;
  // a key is stored: the key field may stay empty
  keySet: boolean;
  modelIdentifier: string;
  modelName?: string;
  // The agent's tools on the NanoKVM itself, as stored. The switch saves
  // on its own, without the API key.
  hostTools: boolean;
  isSavingHostTools: boolean;
  onHostToolsChange: (enabled: boolean) => void | Promise<void>;
  onApiBaseChange: (value: string) => void;
  onApiKeyChange: (value: string) => void;
  onModelIdentifierChange: (value: string) => void;
  onSave: () => void | Promise<void>;
  onCancel?: () => void;
  showCancel?: boolean;
};

export const SidebarModelConfig = ({
  apiBase,
  apiKey,
  disabled,
  isSaving,
  keySet,
  modelIdentifier,
  modelName,
  hostTools,
  isSavingHostTools,
  onHostToolsChange,
  onApiBaseChange,
  onApiKeyChange,
  onModelIdentifierChange,
  onSave,
  onCancel,
  showCancel = false
}: SidebarModelConfigProps) => {
  const { t } = useTranslation();
  const setKeyboardLock = useSetAtom(keyboardLockAtom);
  const keyOptional = modelProviderAllowsEmptyApiKey(modelIdentifier);

  useEffect(() => {
    setKeyboardLock({ source: PICOCLAW_MODEL_CONFIG_KEYBOARD_LOCK_SOURCE, locked: true });
    return () => {
      setKeyboardLock({ source: PICOCLAW_MODEL_CONFIG_KEYBOARD_LOCK_SOURCE, locked: false });
    };
  }, [setKeyboardLock]);

  return (
    <div className="flex flex-1 flex-col overflow-y-auto px-5 pt-10 pb-8">
      {/* Title */}
      <div className="mb-1 text-sm font-semibold text-neutral-100">
        {t('picoclaw.model.requiredTitle')}
      </div>
      <div className="mb-5 text-xs leading-5 text-neutral-500">
        {t('picoclaw.model.requiredDescription')}
        {modelName && <span className="ml-1 text-neutral-400">{modelName}</span>}
      </div>

      {/* Documentation Link */}
      <a
        href="https://docs.picoclaw.io/docs/configuration/model-list/#supported-vendors-and-protocols"
        target="_blank"
        rel="noreferrer"
        className="group border-tint/[0.06] bg-tint/[0.02] hover:border-tint/[0.1] hover:bg-tint/[0.04] mb-5 flex items-center justify-between rounded-lg border p-3 no-underline! decoration-transparent! transition-colors"
      >
        <div className="flex items-center gap-3">
          <div className="border-tint/[0.08] bg-tint/[0.04] flex h-8 w-8 items-center justify-center rounded-md border">
            <BookOpenIcon className="text-sky-400" size={14} />
          </div>
          <div>
            <div className="text-xs font-medium text-neutral-300">
              {t('picoclaw.model.docsTitle', 'Configuration Guide')}
            </div>
            <div className="mt-0.5 text-xs text-neutral-400">
              {t('picoclaw.model.docsDesc', 'Supported models and protocols')}
            </div>
          </div>
        </div>
        <ExternalLinkIcon
          size={14}
          className="text-neutral-500 transition-colors group-hover:text-neutral-300"
        />
      </a>

      {/* Fields */}
      <div className="space-y-4">
        <div>
          <label className="mb-1.5 block text-xs text-neutral-500">
            {t('picoclaw.model.modelIdentifier')}
          </label>
          <Input
            prefix={<CpuIcon size={13} className="text-neutral-500" />}
            placeholder={t('picoclaw.model.modelIdentifierPlaceholder')}
            value={modelIdentifier}
            onChange={(e) => onModelIdentifierChange(e.target.value)}
          />
        </div>
        <div>
          <label className="mb-1.5 block text-xs text-neutral-500">
            {t('picoclaw.model.apiKey')}
          </label>
          <Input.Password
            prefix={<KeyRoundIcon size={13} className="text-neutral-500" />}
            placeholder={t(
              keySet
                ? 'picoclaw.model.apiKeyKeepPlaceholder'
                : keyOptional
                  ? 'picoclaw.model.apiKeyOptionalPlaceholder'
                  : 'picoclaw.model.apiKeyPlaceholder'
            )}
            value={apiKey}
            onChange={(e) => onApiKeyChange(e.target.value)}
          />
        </div>
        <div>
          <label className="mb-1.5 block text-xs text-neutral-500">
            {t('picoclaw.model.apiBase')}
          </label>
          <Input
            prefix={<LinkIcon size={13} className="text-neutral-500" />}
            placeholder={t('picoclaw.model.apiBasePlaceholder')}
            value={apiBase}
            onChange={(e) => onApiBaseChange(e.target.value)}
          />
        </div>
        <div>
          <label className="mb-1.5 flex items-center justify-between text-xs text-neutral-500">
            {t('picoclaw.model.hostTools')}
            <Switch
              size="small"
              checked={hostTools}
              loading={isSavingHostTools}
              disabled={disabled}
              onChange={(checked) => void onHostToolsChange(checked)}
            />
          </label>
          <div className="text-xs leading-5 text-neutral-500">
            {t('picoclaw.model.hostToolsHint')}
          </div>
          {hostTools && (
            <Alert
              className="mt-2"
              type="warning"
              showIcon
              title={t('picoclaw.model.hostToolsWarning')}
            />
          )}
        </div>
      </div>

      {/* Save */}
      <div className="mt-6 flex justify-end gap-2">
        {showCancel && (
          <Button disabled={disabled || isSaving} onClick={onCancel}>
            {t('picoclaw.cancel')}
          </Button>
        )}
        <Button
          icon={<SaveIcon size={13} />}
          loading={isSaving}
          disabled={disabled}
          onClick={() => void onSave()}
          type="primary"
        >
          {t(isSaving ? 'picoclaw.model.saving' : 'picoclaw.model.save')}
        </Button>
      </div>
    </div>
  );
};
