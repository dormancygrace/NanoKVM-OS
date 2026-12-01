// Providers that run without a key (local servers); the server keeps the same list.
const keylessProviders = new Set(['ollama', 'lmstudio', 'vllm', 'llamacpp', 'sglang']);

export function modelProviderAllowsEmptyApiKey(model: string): boolean {
  const identifier = model.trim();
  const slash = identifier.indexOf('/');
  return slash > 0 && keylessProviders.has(identifier.slice(0, slash).trim().toLowerCase());
}

// provider/model, and a key unless one is stored (keySet: an empty field keeps it; the server asks for it
// again when the provider or the API base's server changes) or the provider runs without one. The API base
// is optional: empty, the provider's own.
export function modelConfigComplete(model: string, apiKey: string, keySet = false): boolean {
  const identifier = model.trim();
  const slash = identifier.indexOf('/');
  return (
    slash > 0 &&
    slash < identifier.length - 1 &&
    Boolean(apiKey.trim() || keySet || modelProviderAllowsEmptyApiKey(identifier))
  );
}
