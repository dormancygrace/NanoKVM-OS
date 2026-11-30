// Keep this list aligned with the backend and PicoClaw's local providers.
const keylessProviders = new Set(['ollama', 'lmstudio', 'vllm']);

export function modelProviderAllowsEmptyApiKey(model: string): boolean {
  const identifier = model.trim();
  const slash = identifier.indexOf('/');
  return slash > 0 && keylessProviders.has(identifier.slice(0, slash).trim().toLowerCase());
}

// keySet: a key is stored for the model; an empty field keeps it (the server asks for it again when the API
// base moves to another server).
export function modelConfigComplete(
  model: string,
  apiBase: string,
  apiKey: string,
  keySet = false
): boolean {
  return Boolean(
    model.trim() &&
    apiBase.trim() &&
    (apiKey.trim() || keySet || modelProviderAllowsEmptyApiKey(model))
  );
}
