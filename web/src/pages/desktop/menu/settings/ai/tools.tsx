import { useEffect, useState } from 'react';
import { Alert, Button, message, Segmented, Switch } from 'antd';
import { RotateCcwIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';

import {
  getAITools,
  setAITools,
  type AITool,
  type AIToolAgentChoice,
  type AIToolChanges,
  type AIToolClient,
  type AIToolGroup
} from '@/api/ai-tools.ts';
import { getMCPConfig } from '@/api/mcp.ts';
import { Panel, SettingsSection } from '@/components/ui/settings.tsx';

const groups: AIToolGroup[] = ['view', 'input', 'power', 'media', 'console', 'device', 'camera'];
const clients: AIToolClient[] = ['agent', 'mcp'];
const agentChoices: AIToolAgentChoice[] = ['allow', 'ask', 'deny'];
// For the tools of a group this page does not know.
const otherGroup = 'other' as AIToolGroup;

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

  // (a tool a newer server may add has no name here yet: its own name then)
  const nameOf = (tool: AITool) =>
    t(`settings.ai.tools.names.${tool.name}`, { defaultValue: tool.name });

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
      {[...groups, otherGroup].map((group) => {
        // (a group a newer server may add: its tools are shown last, not left out)
        const list = (tools ?? []).filter((tool) =>
          group === otherGroup ? !groups.includes(tool.group) : tool.group === group
        );
        if (list.length === 0 && (tools || group === otherGroup)) return null;
        return (
          <SettingsSection
            key={group}
            title={t(`settings.ai.tools.groups.${group}.title`)}
            description={t(`settings.ai.tools.groups.${group}.description`)}
          >
            {/* One grid for the panel: the choice's column is as wide as its longest
                label in this language, and the heading stands over it. In a narrow
                panel (a phone) each tool's controls go under its text instead, each
                with its client's name. */}
            <Panel
              flush
              className="divide-line @container grid grid-cols-[minmax(0,1fr)_auto_4rem] divide-y"
            >
              <div className="text-fg-muted col-span-3 grid grid-cols-subgrid items-center gap-x-3 px-4 py-2 text-xs @max-md:hidden">
                <span />
                <span className="text-center">{t('settings.ai.tools.clients.agent')}</span>
                <span className="text-center">{t('settings.ai.tools.clients.mcp')}</span>
              </div>
              {list.map((tool) => (
                <div
                  key={tool.name}
                  className="col-span-3 grid grid-cols-subgrid items-center gap-x-3 px-4 py-3 @max-md:flex @max-md:flex-col @max-md:items-stretch @max-md:gap-2"
                >
                  <div className="min-w-0 space-y-0.5">
                    <div className={tool.available ? 'text-fg' : 'text-fg-muted'}>
                      {nameOf(tool)}
                    </div>
                    <div className="text-fg-muted text-xs">
                      {t(`settings.ai.tools.details.${tool.name}`, { defaultValue: '' })}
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
                  <span className="flex items-center justify-center @max-md:justify-between">
                    <span className="text-fg-muted text-xs @md:hidden">
                      {t('settings.ai.tools.clients.agent')}
                    </span>
                    <Segmented<AIToolAgentChoice>
                      size="small"
                      aria-label={`${nameOf(tool)}: ${t('settings.ai.tools.clients.agent')}`}
                      value={tool.agent}
                      disabled={damaged || unknown || !!saving}
                      options={agentChoices.map((choice) => ({
                        value: choice,
                        label: t(`settings.ai.tools.choices.${choice}`)
                      }))}
                      onChange={(choice) =>
                        void save(`agent:${tool.name}`, { agent: { [tool.name]: choice } })
                      }
                    />
                  </span>
                  <span className="flex items-center justify-center @max-md:justify-between">
                    <span className="text-fg-muted text-xs @md:hidden">
                      {t('settings.ai.tools.clients.mcp')}
                    </span>
                    <Switch
                      aria-label={`${nameOf(tool)}: ${t('settings.ai.tools.clients.mcp')}`}
                      checked={tool.mcp === 'allow'}
                      loading={saving === `mcp:${tool.name}`}
                      disabled={damaged || unknown || (!!saving && saving !== `mcp:${tool.name}`)}
                      onChange={(allowed) =>
                        void save(`mcp:${tool.name}`, {
                          mcp: { [tool.name]: allowed ? 'allow' : 'deny' }
                        })
                      }
                    />
                  </span>
                </div>
              ))}
              {!tools && <div className="text-fg-muted col-span-3 px-4 py-3 text-sm">…</div>}
            </Panel>
          </SettingsSection>
        );
      })}
    </div>
  );
};
