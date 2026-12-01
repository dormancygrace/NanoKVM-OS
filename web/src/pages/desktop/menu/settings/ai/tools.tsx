import { useEffect, useState } from 'react';
import { Alert, Button, message, Switch } from 'antd';
import { RotateCcwIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';

import {
  getAITools,
  setAITools,
  type AITool,
  type AIToolChanges,
  type AIToolClient,
  type AIToolGroup
} from '@/api/ai-tools.ts';
import { getMCPConfig } from '@/api/mcp.ts';
import { Panel, SettingsSection } from '@/components/ui/settings.tsx';

const groups: AIToolGroup[] = ['view', 'input', 'power', 'media', 'console', 'device'];
const clients: AIToolClient[] = ['agent', 'mcp'];

const defaultOf = (tool: AITool, client: AIToolClient) =>
  client === 'agent' ? tool.agentDefault : tool.mcpDefault;

// Settings > AI > Tools: which tools each AI client may use. The built-in
// agent (ZeroClaw) and the external MCP clients share one catalogue; a tool
// that is off for a client is not offered to it and is refused if it asks.
export const AIToolsSettingsPage = () => {
  const { t } = useTranslation();
  const [tools, setTools] = useState<AITool[] | null>(null);
  const [failed, setFailed] = useState(false);
  const [damaged, setDamaged] = useState(false);
  // A save failed and what the device stores could not be read afterwards:
  // the switches may not show what is in effect, so nothing is edited until
  // a read succeeds.
  const [unknown, setUnknown] = useState(false);
  // "<client>:<tool>" of the switch being saved, "reset", or "read".
  const [saving, setSaving] = useState('');
  const [hostControl, setHostControl] = useState<boolean | null>(null);

  useEffect(() => {
    let active = true;
    getAITools()
      .then((rsp) => {
        if (!active) return;
        if (rsp.code === 0) {
          setTools(rsp.data.tools);
          setDamaged(rsp.data.damaged === true);
        } else setFailed(true);
      })
      .catch(() => active && setFailed(true));
    // Only for the note about the MCP's own switch: the page works without it.
    getMCPConfig()
      .then((rsp) => {
        if (active && rsp.code === 0) setHostControl(!!rsp.data.allowHostControl);
      })
      .catch(() => undefined);
    return () => {
      active = false;
    };
  }, []);

  // Shows what the device stores; false when it could not be read.
  async function readStored() {
    try {
      const rsp = await getAITools();
      if (rsp.code !== 0) return false;
      setTools(rsp.data.tools);
      setDamaged(rsp.data.damaged === true);
      return true;
    } catch {
      return false;
    }
  }

  async function save(key: string, changes: AIToolChanges) {
    if (saving) return;
    setSaving(key);
    try {
      const rsp = await setAITools(changes);
      if (rsp.code !== 0) throw new Error();
      setTools(rsp.data.tools);
      setDamaged(rsp.data.damaged === true);
    } catch {
      message.error(t('settings.ai.tools.saveFailed'));
      // The device may have stored the change and failed afterwards (a running
      // agent that did not stop), or its answer was lost: the page shows what
      // is stored, and says so when it cannot tell.
      setUnknown(!(await readStored()));
    } finally {
      setSaving('');
    }
  }

  async function readAgain() {
    if (saving) return;
    setSaving('read');
    setUnknown(!(await readStored()));
    setSaving('');
  }

  const changed = (tools ?? []).some((tool) =>
    clients.some((client) => tool[client] !== defaultOf(tool, client))
  );

  // One request that says what it does. With choices that could not be read
  // it is the only way on: a single switch would write the file anew with
  // every other tool at its default, behind the "off" this page shows.
  function reset() {
    void save('reset', { reset: true });
  }

  if (failed) return <Alert type="error" showIcon title={t('settings.ai.tools.loadFailed')} />;

  return (
    <div className="space-y-6">
      <SettingsSection
        description={t('settings.ai.tools.description')}
        actions={
          <Button
            type="text"
            icon={<RotateCcwIcon size={16} />}
            disabled={(!changed && !damaged) || unknown || !!saving}
            loading={saving === 'reset'}
            onClick={reset}
          >
            {t('settings.ai.tools.reset')}
          </Button>
        }
      >
        <p className="text-fg-muted m-0 text-xs">{t('settings.ai.tools.agentRestart')}</p>
        {damaged && !unknown && (
          <Alert type="warning" showIcon title={t('settings.ai.tools.damaged')} />
        )}
        {unknown && (
          <Alert
            type="warning"
            showIcon
            title={t('settings.ai.tools.unknown')}
            action={
              <Button size="small" loading={saving === 'read'} onClick={() => void readAgain()}>
                {t('settings.ai.tools.readAgain')}
              </Button>
            }
          />
        )}
      </SettingsSection>
      {groups.map((group) => {
        const list = (tools ?? []).filter((tool) => tool.group === group);
        if (tools && list.length === 0) return null;
        return (
          <SettingsSection
            key={group}
            title={t(`settings.ai.tools.groups.${group}.title`)}
            description={t(`settings.ai.tools.groups.${group}.description`)}
          >
            <Panel flush className="divide-line divide-y">
              <div className="text-fg-muted flex items-center justify-end gap-3 px-4 py-2 text-xs">
                {clients.map((client) => (
                  <span key={client} className="w-16 text-center">
                    {t(`settings.ai.tools.clients.${client}`)}
                  </span>
                ))}
              </div>
              {list.map((tool) => (
                <div key={tool.name} className="flex items-center justify-between gap-3 px-4 py-3">
                  <div className="min-w-0 space-y-0.5">
                    <div className={tool.available ? 'text-fg' : 'text-fg-muted'}>
                      {t(`settings.ai.tools.names.${tool.name}`)}
                    </div>
                    <div className="text-fg-muted text-xs">
                      {t(`settings.ai.tools.details.${tool.name}`)}
                    </div>
                    {/* Said at the tool it governs: a group may hold tools of both kinds. */}
                    {tool.host && hostControl === false && (
                      <div className="text-fg-muted text-xs italic">
                        {t('settings.ai.tools.hostControlOff', {
                          name: t('settings.mcp.hostControl')
                        })}
                      </div>
                    )}
                    {!tool.available && (
                      <div className="text-fg-muted text-xs italic">
                        {t('settings.ai.tools.unavailable')}
                      </div>
                    )}
                  </div>
                  <div className="flex shrink-0 items-center gap-3">
                    {clients.map((client) => {
                      const key = `${client}:${tool.name}`;
                      return (
                        <span key={client} className="flex w-16 justify-center">
                          <Switch
                            aria-label={`${t(`settings.ai.tools.names.${tool.name}`)}: ${t(`settings.ai.tools.clients.${client}`)}`}
                            checked={tool[client]}
                            loading={saving === key}
                            disabled={damaged || unknown || (!!saving && saving !== key)}
                            onChange={(allowed) =>
                              void save(key, {
                                [client]: { [tool.name]: allowed ? 'allow' : 'deny' }
                              })
                            }
                          />
                        </span>
                      );
                    })}
                  </div>
                </div>
              ))}
              {!tools && <div className="text-fg-muted px-4 py-3 text-sm">…</div>}
            </Panel>
          </SettingsSection>
        );
      })}
    </div>
  );
};
