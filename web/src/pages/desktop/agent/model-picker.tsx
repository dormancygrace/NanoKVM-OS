import { useEffect, useMemo, useState } from 'react';
import { AutoComplete, Input, Select } from 'antd';
import { CpuIcon, ServerIcon } from 'lucide-react';
import { useTranslation } from 'react-i18next';

import {
  catalogModels,
  customModelProvider,
  findModelProvider,
  modelProviders,
  modelSuitsAgent,
  splitModelIdentifier,
  type CatalogModel
} from '@/lib/model-catalog.ts';

// The provider and the model of a provider/model identifier, as two fields.

type FieldProps = {
  id?: string;
  // provider/model
  identifier: string;
  onChange: (identifier: string) => void;
};

export const ModelProviderSelect = ({ id, identifier, onChange }: FieldProps) => {
  const { t } = useTranslation();
  const { provider: storedProvider, model } = splitModelIdentifier(identifier);
  const provider = findModelProvider(storedProvider)?.id ?? storedProvider;

  const options = useMemo(() => {
    const list = modelProviders.map((p) => ({ value: p.id, label: p.label }));
    list.push({ value: customModelProvider, label: t('picoclaw.model.customProvider') });
    // a stored name of an OpenAI-compatible server
    if (provider && !findModelProvider(provider) && provider !== customModelProvider)
      list.push({ value: provider, label: provider });
    return list;
  }, [provider, t]);

  return (
    <Select
      id={id}
      className="w-full"
      showSearch
      optionFilterProp="label"
      prefix={<ServerIcon size={14} className="text-fg-muted" />}
      placeholder={t('picoclaw.model.providerPlaceholder')}
      value={provider || undefined}
      options={options}
      // a model of one provider means nothing to another
      onChange={(value: string) => onChange(`${value}/${value === provider ? model : ''}`)}
    />
  );
};

export const ModelNameInput = ({ id, identifier, onChange }: FieldProps) => {
  const { t } = useTranslation();
  const { provider, model } = splitModelIdentifier(identifier);
  const listed = Boolean(findModelProvider(provider)?.catalog);
  const [models, setModels] = useState<CatalogModel[]>([]);
  const [state, setState] = useState<'idle' | 'loading' | 'failed'>('idle');

  useEffect(() => {
    let current = true;
    setModels([]);
    if (!listed) {
      setState('idle');
      return;
    }
    setState('loading');
    catalogModels(provider).then(
      (list) => {
        if (!current) return;
        setModels(list);
        setState('idle');
      },
      () => {
        if (current) setState('failed');
      }
    );
    return () => {
      current = false;
    };
  }, [provider, listed]);

  const options = useMemo(() => {
    const price = (m: CatalogModel) =>
      m.input === undefined || m.output === undefined
        ? ''
        : t('picoclaw.model.price', { input: formatPrice(m.input), output: formatPrice(m.output) });
    const note = (m: CatalogModel) =>
      modelSuitsAgent(m)
        ? price(m)
        : m.deprecated
          ? t('picoclaw.model.deprecated')
          : !m.tools
            ? t('picoclaw.model.noTools')
            : t('picoclaw.model.noImages');
    // The whole list for a chosen model; the matching ones while a name is being typed.
    const query = model.toLowerCase();
    const typing = query !== '' && !models.some((m) => m.id.toLowerCase() === query);
    const matching = typing ? models.filter((m) => m.id.toLowerCase().includes(query)) : models;
    const option = (m: CatalogModel) => ({
      value: m.id,
      label: (
        <div className="flex items-center justify-between gap-3">
          <span className={modelSuitsAgent(m) ? 'text-fg truncate' : 'text-fg-muted truncate'}>
            {m.id}
          </span>
          <span className="text-fg-muted shrink-0 text-xs">{note(m)}</span>
        </div>
      )
    });
    const suitable = matching.filter(modelSuitsAgent);
    const other = matching.filter((m) => !modelSuitsAgent(m));
    return [
      ...(suitable.length
        ? [{ label: t('picoclaw.model.suitable'), options: suitable.map(option) }]
        : []),
      ...(other.length
        ? [{ label: t('picoclaw.model.unsuitable'), options: other.map(option) }]
        : [])
    ];
  }, [models, model, t]);

  const hint =
    state === 'loading'
      ? 'picoclaw.model.catalogLoading'
      : state === 'failed'
        ? 'picoclaw.model.catalogFailed'
        : listed
          ? 'picoclaw.model.catalogSource'
          : provider
            ? 'picoclaw.model.catalogNone'
            : '';

  return (
    <>
      <AutoComplete
        className="w-full"
        disabled={!provider}
        value={model}
        options={options}
        onChange={(value: string) => onChange(`${provider}/${value.trim()}`)}
      >
        <Input
          id={id}
          prefix={<CpuIcon size={14} className="text-fg-muted" />}
          placeholder={t('picoclaw.model.modelNamePlaceholder')}
        />
      </AutoComplete>
      {hint && <div className="text-fg-muted mt-1 text-xs">{t(hint)}</div>}
    </>
  );
};

// Pad small prices to cents without rounding e.g. $0.024 down to $0.02.
function formatPrice(value: number): string {
  const cents = value.toFixed(2);
  return value < 10 && Number(cents) === value ? cents : String(value);
}
