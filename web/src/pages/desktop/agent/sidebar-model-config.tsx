import { useEffect, useState } from 'react';
import { Button, Input, Modal } from 'antd';
import { useSetAtom } from 'jotai';
import {
  BookOpenIcon,
  ExternalLinkIcon,
  KeyRoundIcon,
  LinkIcon,
  SaveIcon,
  TrashIcon
} from 'lucide-react';
import { useTranslation } from 'react-i18next';

import { modelProviderAllowsEmptyApiKey } from '@/lib/agent-model.ts';
import { modelNeedsApiBase } from '@/lib/model-catalog.ts';
import { keyboardLockAtom } from '@/jotai/keyboard.ts';
import { dialogWidth } from '@/components/ui/dialog.ts';

import { AGENT_MODEL_CONFIG_KEYBOARD_LOCK_SOURCE } from './keyboard-lock.ts';
import { ModelNameInput, ModelProviderSelect } from './model-picker.tsx';

type SidebarModelConfigProps = {
  apiBase: string;
  apiKey: string;
  disabled?: boolean;
  isSaving: boolean;
  modelIdentifier: string;
  modelName?: string;
  // a key is stored: the key field may stay empty
  keySet: boolean;
  onApiBaseChange: (value: string) => void;
  onApiKeyChange: (value: string) => void;
  onModelIdentifierChange: (value: string) => void;
  onSave: () => void | Promise<void>;
  onCancel?: () => void;
  showCancel?: boolean;
  // Removing the add-on is at the foot of its settings.
  isUninstalling?: boolean;
  onUninstall?: () => void | Promise<void>;
};

export const SidebarModelConfig = ({
  apiBase,
  apiKey,
  disabled,
  isSaving,
  modelIdentifier,
  modelName,
  keySet,
  onApiBaseChange,
  onApiKeyChange,
  onModelIdentifierChange,
  onSave,
  onCancel,
  showCancel = false,
  isUninstalling = false,
  onUninstall
}: SidebarModelConfigProps) => {
  const { t } = useTranslation();
  const [confirming, setConfirming] = useState(false);
  const setKeyboardLock = useSetAtom(keyboardLockAtom);
  const keyOptional = modelProviderAllowsEmptyApiKey(modelIdentifier);

  useEffect(() => {
    setKeyboardLock({ source: AGENT_MODEL_CONFIG_KEYBOARD_LOCK_SOURCE, locked: true });
    return () => {
      setKeyboardLock({ source: AGENT_MODEL_CONFIG_KEYBOARD_LOCK_SOURCE, locked: false });
    };
  }, [setKeyboardLock]);

  return (
    <div className="flex flex-1 flex-col overflow-y-auto px-5 pt-10 pb-8">
      {/* Title */}
      <div className="text-fg mb-1 text-sm font-semibold">{t('picoclaw.model.requiredTitle')}</div>
      <div className="text-fg-muted mb-5 text-xs leading-5">
        {t('picoclaw.model.requiredDescription')}
        {modelName && <span className="text-fg-muted ml-1">{modelName}</span>}
      </div>

      {/* Documentation Link */}
      <a
        href="https://docs.zeroclaw.com/master/en/providers/catalog.html"
        target="_blank"
        rel="noreferrer"
        className="group border-tint/[0.06] bg-tint/[0.02] hover:border-tint/[0.1] hover:bg-tint/[0.04] mb-5 flex items-center justify-between rounded-lg border p-3 no-underline! decoration-transparent! transition-colors"
      >
        <div className="flex items-center gap-3">
          <div className="border-tint/[0.08] bg-tint/[0.04] flex h-8 w-8 items-center justify-center rounded-md border">
            <BookOpenIcon className="text-info" size={14} />
          </div>
          <div>
            <div className="text-fg text-xs font-medium">
              {t('picoclaw.model.docsTitle', 'Configuration Guide')}
            </div>
            <div className="text-fg-muted mt-0.5 text-xs">
              {t('picoclaw.model.docsDesc', 'Supported models and protocols')}
            </div>
          </div>
        </div>
        <ExternalLinkIcon
          size={14}
          className="text-fg-muted group-hover:text-fg transition-colors"
        />
      </a>

      {/* Fields */}
      <div className="space-y-4">
        <div>
          <label htmlFor="agent-sidebar-provider" className="text-fg-muted mb-1.5 block text-xs">
            {t('picoclaw.model.provider')}
          </label>
          <ModelProviderSelect
            id="agent-sidebar-provider"
            identifier={modelIdentifier}
            onChange={onModelIdentifierChange}
          />
        </div>
        <div>
          <label htmlFor="agent-sidebar-model" className="text-fg-muted mb-1.5 block text-xs">
            {t('picoclaw.model.modelName')}
          </label>
          <ModelNameInput
            id="agent-sidebar-model"
            identifier={modelIdentifier}
            onChange={onModelIdentifierChange}
          />
        </div>
        <div>
          <label className="text-fg-muted mb-1.5 block text-xs">{t('picoclaw.model.apiKey')}</label>
          <Input.Password
            prefix={<KeyRoundIcon size={14} className="text-fg-muted" />}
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
          <label className="text-fg-muted mb-1.5 block text-xs">
            {t('picoclaw.model.apiBase')}
          </label>
          <Input
            prefix={<LinkIcon size={14} className="text-fg-muted" />}
            placeholder={t(
              modelNeedsApiBase(modelIdentifier)
                ? 'picoclaw.model.apiBaseRequiredPlaceholder'
                : 'picoclaw.model.apiBasePlaceholder'
            )}
            value={apiBase}
            onChange={(e) => onApiBaseChange(e.target.value)}
          />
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
          icon={<SaveIcon size={14} />}
          loading={isSaving}
          disabled={disabled}
          onClick={() => void onSave()}
          type="primary"
        >
          {t(isSaving ? 'picoclaw.model.saving' : 'picoclaw.model.save')}
        </Button>
      </div>

      {onUninstall && (
        <div className="border-tint/[0.06] mt-8 border-t pt-4">
          <Button
            type="text"
            danger
            size="small"
            icon={<TrashIcon size={14} />}
            loading={isUninstalling}
            disabled={disabled || isSaving}
            onClick={() => setConfirming(true)}
          >
            {t('picoclaw.uninstall.confirmTitle')}
          </Button>
          <Modal
            title={t('picoclaw.uninstall.confirmTitle')}
            open={confirming}
            onOk={() => {
              setConfirming(false);
              void onUninstall();
            }}
            onCancel={() => setConfirming(false)}
            okText={t('picoclaw.uninstall.confirmOk')}
            cancelText={t('picoclaw.uninstall.confirmCancel')}
            okButtonProps={{ danger: true }}
            width={dialogWidth.small}
            centered
          >
            <p className="text-fg-muted text-sm">{t('picoclaw.uninstall.confirmContent')}</p>
          </Modal>
        </div>
      )}
    </div>
  );
};
