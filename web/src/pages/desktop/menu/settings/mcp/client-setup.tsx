import { useState } from 'react';
import { Button, message, Select } from 'antd';
import { CopyIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';

import { writeClipboardText } from '@/lib/clipboard.ts';
import { Panel } from '@/components/ui/settings.tsx';

import { buildClientConfig, mcpClients } from './client-config.ts';
import type { MCPClient } from './client-config.ts';
import { ConfigPreview } from './config-preview.tsx';

const options = mcpClients.map(([value, label]) => ({ value, label }));

type Props = {
  endpoint: URL;
  token: string;
  showToken: boolean;
};

export function ClientSetup({ endpoint, token, showToken }: Props) {
  const { t } = useTranslation();
  const [client, setClient] = useState<MCPClient>();

  async function copyConfig() {
    if (!client) return;
    try {
      await writeClipboardText(buildClientConfig(client, endpoint, token));
      message.success(t('settings.mcp.configCopied'));
    } catch {
      message.error(t('settings.mcp.copyFailed'));
    }
  }

  return (
    <Panel className="mt-4 space-y-3">
      <label htmlFor="mcp-client" className="text-fg block text-sm font-medium">
        {t('settings.mcp.clientSetup')}
      </label>
      <Select<MCPClient>
        id="mcp-client"
        aria-label={t('settings.mcp.clientSetup')}
        className="w-full sm:max-w-xs"
        placeholder={t('settings.mcp.selectClient')}
        options={options}
        value={client}
        onChange={setClient}
      />
      {client && (
        <>
          <p className="text-fg-muted text-sm">{t('settings.mcp.setupInstructions.' + client)}</p>
          <pre
            className="border-line bg-surface text-fg max-h-64 overflow-auto rounded-lg border p-3 text-xs break-all whitespace-pre-wrap"
            dir="ltr"
          >
            <ConfigPreview
              text={buildClientConfig(client, endpoint, showToken ? token : '••••••••')}
              isForm={client === 'openWebUi'}
            />
          </pre>
          <div className="flex flex-wrap items-center gap-3">
            <Button icon={<CopyIcon size={14} />} onClick={copyConfig}>
              {t('settings.mcp.copyConfig')}
            </Button>
            {!showToken && (
              <span className="text-fg-muted text-xs">{t('settings.mcp.copyIncludesToken')}</span>
            )}
          </div>
        </>
      )}
    </Panel>
  );
}
