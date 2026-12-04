import { useCallback, useEffect, useMemo, useRef, useState } from 'react';
import type { ReactNode } from 'react';
import { Alert, message, Modal, Switch } from 'antd';
import { useSetAtom } from 'jotai';
import { CheckIcon, CopyIcon, EyeIcon, EyeOffIcon, RefreshCcwIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';

import * as api from '@/api/mcp.ts';
import type { MCPConfig } from '@/api/mcp.ts';
import { writeClipboardText } from '@/lib/clipboard.ts';
import { getBaseUrl } from '@/lib/service.ts';
import { showRequestError } from '@/lib/show-request-error.ts';
import { pollWhileVisible } from '@/lib/visible-poll.ts';
import { aiControlStatusAtom, normalizeAIControlStatus } from '@/jotai/ai-control.ts';
import { IconButton, Panel, SettingRow } from '@/components/ui/settings.tsx';

import { ClientSetup } from './client-setup.tsx';

function maskKey(key: string) {
  if (!key) return '-';
  if (key.length <= 16) return `${key.slice(0, 4)}...${key.slice(-4)}`;
  return `${key.slice(0, 12)}...${key.slice(-6)}`;
}

function responseMessage(rsp: { msg?: string; message?: string }) {
  return rsp.msg || rsp.message || '';
}

export const MCP = () => {
  const { t } = useTranslation();
  const [modal, contextHolder] = Modal.useModal();
  const setAIControlStatus = useSetAtom(aiControlStatusAtom);
  const [config, setConfig] = useState<MCPConfig>({
    enabled: false,
    apiKey: '',
    controlMode: 'agent',
    transitioning: false
  });
  const [isLoading, setIsLoading] = useState(false);
  const [loadFailed, setLoadFailed] = useState(false);
  const [isKeyVisible, setIsKeyVisible] = useState(false);
  const [isEndpointCopied, setIsEndpointCopied] = useState(false);
  const [isHttpEndpointCopied, setIsHttpEndpointCopied] = useState(false);
  const [isKeyCopied, setIsKeyCopied] = useState(false);
  const isLoadingRef = useRef(false);
  const silentRefreshRef = useRef(false);
  const actionVersionRef = useRef(0);

  const endpoint = useMemo(() => new URL('/api/mcp', getBaseUrl('http')), []);
  const httpEndpoint = new URL(endpoint);
  httpEndpoint.protocol = 'http:';
  httpEndpoint.port = String(config.httpPort ?? 80);
  const clientEndpoint = config.allowPlainHttp ? httpEndpoint : endpoint;
  const displayKey = isKeyVisible ? config.apiKey || '-' : maskKey(config.apiKey);

  const syncConfig = useCallback(
    (nextConfig: MCPConfig) => {
      setConfig(nextConfig);
      const nextControlStatus = normalizeAIControlStatus(nextConfig, 'mcp_config');
      if (nextControlStatus) {
        setAIControlStatus(nextControlStatus);
      }
    },
    [setAIControlStatus]
  );

  const updateLoading = useCallback((loading: boolean) => {
    isLoadingRef.current = loading;
    setIsLoading(loading);
  }, []);

  const getConfig = useCallback(
    (silent = false) => {
      if (silent) {
        if (isLoadingRef.current || silentRefreshRef.current) return;
        silentRefreshRef.current = true;
      } else {
        updateLoading(true);
      }
      const actionVersion = actionVersionRef.current;

      api
        .getMCPConfig()
        .then((rsp) => {
          if (rsp.code !== 0) {
            if (!silent) setLoadFailed(true);
            return;
          }
          if (silent && actionVersion !== actionVersionRef.current) return;
          setLoadFailed(false);
          syncConfig(rsp.data);
          if (!rsp.data.enabled) setIsKeyVisible(false);
        })
        .catch(() => {
          if (!silent) setLoadFailed(true);
        })
        .finally(() => {
          if (silent) silentRefreshRef.current = false;
          else updateLoading(false);
        });
    },
    [syncConfig, updateLoading]
  );

  useEffect(() => {
    getConfig();
    const stopPolling = pollWhileVisible(() => getConfig(true), 3000);
    return () => stopPolling();
  }, [getConfig]);

  function updateEnabled(enabled: boolean) {
    if (isLoading) return;
    actionVersionRef.current += 1;
    updateLoading(true);
    api
      .setMCPEnabled(enabled)
      .then((rsp) => {
        if (rsp.code !== 0) {
          message.error(responseMessage(rsp) || t('settings.mcp.failed'));
          return;
        }
        syncConfig(rsp.data);
        if (!enabled) setIsKeyVisible(false);
      })
      .catch((err) => showRequestError(err, 'settings.mcp.failed'))
      .finally(() => updateLoading(false));
  }

  function setEnabled(enabled: boolean) {
    if (!enabled) {
      updateEnabled(false);
      return;
    }

    modal.confirm({
      title: t('settings.mcp.enableConfirmTitle'),
      content: <span className="text-fg-muted text-sm">{t('settings.mcp.enableConfirmDesc')}</span>,
      okText: t('settings.mcp.okBtn'),
      okButtonProps: { danger: true, type: 'default' },
      cancelButtonProps: { type: 'primary' },
      focusable: { autoFocusButton: 'cancel' },
      cancelText: t('settings.mcp.cancelBtn'),
      onOk: () => updateEnabled(true)
    });
  }

  function updateOption(enabled: boolean, save: typeof api.setMCPHostControl) {
    if (isLoading) return;
    actionVersionRef.current += 1;
    updateLoading(true);
    save(enabled)
      .then((rsp) => {
        if (rsp.code !== 0) {
          message.error(responseMessage(rsp) || t('settings.mcp.failed'));
          return;
        }
        syncConfig(rsp.data);
      })
      .catch((err) => showRequestError(err, 'settings.mcp.failed'))
      .finally(() => updateLoading(false));
  }

  function setOption(
    enabled: boolean,
    save: typeof api.setMCPHostControl,
    title: string,
    description: string
  ) {
    if (!enabled) {
      updateOption(false, save);
      return;
    }

    modal.confirm({
      title,
      content: <span className="text-fg-muted text-sm">{description}</span>,
      okText: t('settings.mcp.okBtn'),
      okButtonProps: { danger: true, type: 'default' },
      cancelButtonProps: { type: 'primary' },
      focusable: { autoFocusButton: 'cancel' },
      cancelText: t('settings.mcp.cancelBtn'),
      onOk: () => updateOption(true, save)
    });
  }

  async function copyText(text: string, setCopied: (copied: boolean) => void) {
    if (!text) return;
    try {
      await writeClipboardText(text);
      setCopied(true);
      window.setTimeout(() => setCopied(false), 2000);
    } catch {
      message.error(
        t('settings.mcp.copyFailed', {
          defaultValue: 'Copy failed. Copy manually.'
        })
      );
    }
  }

  function regenerateKey() {
    if (isLoading || !config.enabled) return;
    modal.confirm({
      title: t('settings.mcp.regenerateConfirmTitle'),
      content: (
        <span className="text-fg-muted text-sm">{t('settings.mcp.regenerateConfirmDesc')}</span>
      ),
      okText: t('settings.mcp.okBtn'),
      okButtonProps: { danger: true, type: 'default' },
      cancelButtonProps: { type: 'primary' },
      focusable: { autoFocusButton: 'cancel' },
      cancelText: t('settings.mcp.cancelBtn'),
      onOk: async () => {
        actionVersionRef.current += 1;
        updateLoading(true);
        try {
          const rsp = await api.regenerateMCPAPIKey();
          if (rsp.code !== 0) {
            message.error(responseMessage(rsp) || t('settings.mcp.failed'));
            return;
          }
          syncConfig(rsp.data);
          setIsKeyVisible(false);
        } catch (err) {
          showRequestError(err, 'settings.mcp.failed');
        } finally {
          updateLoading(false);
        }
      }
    });
  }

  return (
    <>
      {contextHolder}

      <div className="space-y-6">
        {loadFailed && <Alert type="error" showIcon title={t('settings.mcp.failed')} />}
        {/* The risk exists only while the endpoint is open. */}
        {config.enabled && (
          <Alert type="warning" showIcon title={t('settings.mcp.securityWarning')} />
        )}

        <SettingRow
          label={t('settings.mcp.service')}
          description={t('settings.mcp.serviceDesc')}
          htmlFor="mcp-service"
        >
          <Switch
            id="mcp-service"
            aria-label={t('settings.mcp.service')}
            aria-describedby="mcp-service-description"
            checked={config.enabled}
            loading={isLoading || config.transitioning}
            disabled={config.transitioning}
            onChange={(enabled) => setEnabled(enabled)}
          />
        </SettingRow>

        {config.enabled && (
          <div className="animate-in fade-in slide-in-from-top-2 duration-300">
            <Panel flush className="divide-line divide-y overflow-hidden">
              {endpoint.protocol === 'https:' && (
                <CredentialRow
                  label={t('settings.mcp.endpoint')}
                  value={endpoint.href}
                  copyLabel={t('settings.mcp.copyValue', { label: t('settings.mcp.endpoint') })}
                  copied={isEndpointCopied}
                  onCopy={() => copyText(endpoint.href, setIsEndpointCopied)}
                />
              )}
              {config.allowPlainHttp && (
                <CredentialRow
                  label={t('settings.mcp.httpEndpoint')}
                  value={httpEndpoint.href}
                  copyLabel={t('settings.mcp.copyValue', { label: t('settings.mcp.httpEndpoint') })}
                  copied={isHttpEndpointCopied}
                  onCopy={() => copyText(httpEndpoint.href, setIsHttpEndpointCopied)}
                />
              )}
              <CredentialRow
                label={t('settings.mcp.apiKey')}
                value={displayKey}
                copyLabel={t('settings.mcp.copyValue', { label: t('settings.mcp.apiKey') })}
                copied={isKeyCopied}
                onCopy={() => copyText(config.apiKey, setIsKeyCopied)}
                disabled={!config.apiKey}
                actions={
                  <>
                    <IconButton
                      label={t(isKeyVisible ? 'settings.mcp.hideKey' : 'settings.mcp.showKey')}
                      className="text-fg-muted hover:text-fg"
                      icon={isKeyVisible ? <EyeOffIcon size={14} /> : <EyeIcon size={14} />}
                      disabled={!config.apiKey}
                      onClick={() => setIsKeyVisible((visible) => !visible)}
                    />
                    <IconButton
                      label={t('settings.mcp.regenerateKey')}
                      className="text-fg-muted hover:text-fg"
                      loading={isLoading}
                      icon={<RefreshCcwIcon size={14} />}
                      onClick={regenerateKey}
                    />
                  </>
                }
              />
            </Panel>
            {(config.allowPlainHttp || endpoint.protocol === 'https:') && config.apiKey && (
              <ClientSetup
                endpoint={clientEndpoint}
                token={config.apiKey}
                showToken={isKeyVisible}
              />
            )}
            <div className="mt-6">
              {config.allowPlainHttp !== undefined && (
                <SettingRow
                  label={t('settings.mcp.plainHttp')}
                  description={t('settings.mcp.plainHttpDesc')}
                  htmlFor="mcp-plain-http"
                >
                  <Switch
                    id="mcp-plain-http"
                    aria-label={t('settings.mcp.plainHttp')}
                    aria-describedby="mcp-plain-http-description"
                    checked={config.allowPlainHttp}
                    loading={isLoading}
                    onChange={(enabled) =>
                      setOption(
                        enabled,
                        api.setMCPPlainHttp,
                        t('settings.mcp.plainHttpConfirm'),
                        t('settings.mcp.plainHttpDesc')
                      )
                    }
                  />
                </SettingRow>
              )}
              <SettingRow
                label={t('settings.mcp.hostControl')}
                description={t('settings.mcp.hostControlDesc')}
                htmlFor="mcp-host-control"
              >
                <Switch
                  id="mcp-host-control"
                  aria-label={t('settings.mcp.hostControl')}
                  aria-describedby="mcp-host-control-description"
                  checked={!!config.allowHostControl}
                  loading={isLoading}
                  onChange={(enabled) =>
                    setOption(
                      enabled,
                      api.setMCPHostControl,
                      t('settings.mcp.hostControlConfirmTitle'),
                      t('settings.mcp.hostControlConfirmDesc')
                    )
                  }
                />
              </SettingRow>
            </div>
          </div>
        )}
      </div>
    </>
  );
};

type CredentialRowProps = {
  label: string;
  value: string;
  copyLabel: string;
  copied: boolean;
  onCopy: () => void;
  disabled?: boolean;
  actions?: ReactNode;
};

const CredentialRow = ({
  label,
  value,
  copyLabel,
  copied,
  onCopy,
  disabled = false,
  actions
}: CredentialRowProps) => (
  <div className="group hover:bg-surface-raised flex flex-col gap-2 px-4 py-3 transition-colors sm:flex-row sm:items-center sm:justify-between">
    <span className="text-fg-muted w-24 shrink-0 text-sm font-medium">{label}</span>
    <div className="flex min-w-0 items-center justify-between gap-2">
      <span className="text-fg min-w-0 flex-1 truncate font-mono text-sm select-all">{value}</span>
      <div className="flex shrink-0 items-center space-x-1 sm:ml-4">
        {actions}
        <IconButton
          label={copyLabel}
          className="text-fg-muted hover:text-fg"
          icon={copied ? <CheckIcon size={14} className="text-success" /> : <CopyIcon size={14} />}
          disabled={disabled}
          onClick={onCopy}
        />
      </div>
    </div>
  </div>
);
