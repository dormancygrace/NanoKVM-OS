// The model providers the agent form offers and their models, from the public models.dev catalog (the one
// ZeroClaw reads prices from). The browser fetches it: about 7 MB of JSON is too much for the NanoKVM's memory.

// The provider families the server accepts (server-cpp/src/ai/agent_store.cpp, families()), without Bedrock,
// which needs settings the form does not offer. catalog: the provider's key in models.dev (ZeroClaw's
// zeroclaw-providers/src/catalog.rs); none for local servers and providers models.dev does not list.
export type ModelProvider = { id: string; label: string; catalog?: string };

export const modelProviders: ModelProvider[] = [
  { id: 'openai', label: 'OpenAI', catalog: 'openai' },
  { id: 'anthropic', label: 'Anthropic', catalog: 'anthropic' },
  { id: 'gemini', label: 'Google Gemini', catalog: 'google' },
  { id: 'openrouter', label: 'OpenRouter', catalog: 'openrouter' },
  { id: 'xai', label: 'xAI', catalog: 'xai' },
  { id: 'mistral', label: 'Mistral', catalog: 'mistral' },
  { id: 'deepseek', label: 'DeepSeek', catalog: 'deepseek' },
  { id: 'groq', label: 'Groq', catalog: 'groq' },
  { id: 'cerebras', label: 'Cerebras', catalog: 'cerebras' },
  { id: 'together', label: 'Together AI', catalog: 'togetherai' },
  { id: 'fireworks', label: 'Fireworks AI', catalog: 'fireworks-ai' },
  { id: 'deepinfra', label: 'DeepInfra', catalog: 'deepinfra' },
  { id: 'huggingface', label: 'Hugging Face', catalog: 'huggingface' },
  { id: 'nvidia', label: 'NVIDIA', catalog: 'nvidia' },
  { id: 'nebius', label: 'Nebius', catalog: 'nebius' },
  { id: 'sambanova', label: 'SambaNova', catalog: 'sambanova' },
  { id: 'cohere', label: 'Cohere', catalog: 'cohere' },
  { id: 'perplexity', label: 'Perplexity', catalog: 'perplexity' },
  { id: 'venice', label: 'Venice', catalog: 'venice' },
  { id: 'novita', label: 'Novita AI', catalog: 'novita-ai' },
  { id: 'siliconflow', label: 'SiliconFlow', catalog: 'siliconflow' },
  { id: 'cloudflare', label: 'Cloudflare Workers AI', catalog: 'cloudflare-workers-ai' },
  { id: 'github_models', label: 'GitHub Models' },
  { id: 'qwen', label: 'Qwen (Alibaba)', catalog: 'alibaba' },
  { id: 'moonshot', label: 'Moonshot (Kimi)', catalog: 'moonshotai' },
  { id: 'glm', label: 'GLM (Zhipu)', catalog: 'zhipuai' },
  { id: 'zai', label: 'Z.ai', catalog: 'zai' },
  { id: 'minimax', label: 'MiniMax', catalog: 'minimax' },
  { id: 'doubao', label: 'Doubao (ByteDance)' },
  { id: 'hunyuan', label: 'Hunyuan (Tencent)' },
  { id: 'qianfan', label: 'Qianfan (Baidu)' },
  { id: 'baichuan', label: 'Baichuan' },
  { id: 'yi', label: '01.AI Yi' },
  { id: 'hyperbolic', label: 'Hyperbolic' },
  { id: 'telnyx', label: 'Telnyx' },
  { id: 'litellm', label: 'LiteLLM' },
  { id: 'ollama', label: 'Ollama' },
  { id: 'lmstudio', label: 'LM Studio' },
  { id: 'llamacpp', label: 'llama.cpp' },
  { id: 'vllm', label: 'vLLM' },
  { id: 'sglang', label: 'SGLang' }
];

// Any other name with an API base: an OpenAI-compatible server (the server's "custom" family).
export const customModelProvider = 'custom';

export function findModelProvider(id: string): ModelProvider | undefined {
  // Match provider_of() for names saved with the old free-text field.
  const family = id.toLowerCase().replace(/-/g, '_');
  return modelProviders.find((p) => p.id === family);
}

// provider/model, split at the first slash (model names may hold more: openrouter/openai/gpt-6-luna).
export function splitModelIdentifier(identifier: string): { provider: string; model: string } {
  const slash = identifier.indexOf('/');
  if (slash < 0) return { provider: identifier.trim(), model: '' };
  return { provider: identifier.slice(0, slash).trim(), model: identifier.slice(slash + 1).trim() };
}

// A provider the list does not hold is an OpenAI-compatible server at the API base.
export function modelNeedsApiBase(identifier: string): boolean {
  const { provider } = splitModelIdentifier(identifier);
  return provider !== '' && !findModelProvider(provider);
}

export type CatalogModel = {
  id: string;
  name: string;
  // USD per 1M tokens
  input?: number;
  output?: number;
  tools: boolean;
  images: boolean;
  deprecated: boolean;
};

// The agent calls the NanoKVM's tools and looks at screenshots.
export function modelSuitsAgent(m: CatalogModel): boolean {
  return m.tools && m.images && !m.deprecated;
}

type RawModel = {
  id?: string;
  name?: string;
  tool_call?: boolean;
  status?: string;
  modalities?: { input?: string[]; output?: string[] };
  cost?: { input?: number; output?: number };
};

let catalog: Promise<Map<string, CatalogModel[]>> | undefined;

async function loadCatalog(): Promise<Map<string, CatalogModel[]>> {
  const res = await fetch('https://models.dev/api.json', { credentials: 'omit' });
  if (!res.ok) throw new Error(`models.dev: ${res.status}`);
  const data = (await res.json()) as Record<string, { models?: Record<string, RawModel> }>;
  const wanted = new Set(modelProviders.flatMap((p) => (p.catalog ? [p.catalog] : [])));
  const byProvider = new Map<string, CatalogModel[]>();
  for (const key of wanted) {
    const models: CatalogModel[] = [];
    for (const raw of Object.values(data[key]?.models ?? {})) {
      if (!raw.id) continue;
      const output = raw.modalities?.output ?? ['text'];
      // Chat models only: not embeddings, images or speech.
      if (!output.includes('text')) continue;
      models.push({
        id: raw.id,
        name: raw.name ?? raw.id,
        input: raw.cost?.input,
        output: raw.cost?.output,
        tools: raw.tool_call === true,
        images: raw.modalities?.input?.includes('image') ?? false,
        deprecated: raw.status === 'deprecated'
      });
    }
    // Suitable models first, each group by input price, unknown prices last.
    models.sort(
      (a, b) =>
        Number(modelSuitsAgent(b)) - Number(modelSuitsAgent(a)) ||
        (a.input ?? Infinity) - (b.input ?? Infinity) ||
        a.id.localeCompare(b.id)
    );
    byProvider.set(key, models);
  }
  return byProvider;
}

// The models of one provider; an empty list when models.dev does not list it or cannot be reached.
export async function catalogModels(provider: string): Promise<CatalogModel[]> {
  const key = findModelProvider(provider)?.catalog;
  if (!key) return [];
  catalog ??= loadCatalog().catch((e: unknown) => {
    catalog = undefined;
    throw e;
  });
  return (await catalog).get(key) ?? [];
}
