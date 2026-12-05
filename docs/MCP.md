# Connect an MCP client to NanoKVM

1. In the NanoKVM web interface, open **AI → MCP** and enable **Remote control MCP**.
2. Keep HTTPS if the client trusts the device certificate and the address matches a name on the certificate. For a trusted LAN or VPN, you can enable **Allow MCP over HTTP**. HTTP is off by default. When the web interface uses HTTPS, the switch only opens `/api/mcp` on the HTTP listener. It also controls MCP access on devices where plain HTTP was enabled for the entire web server.
3. Under **Client setup**, choose your application and select **Copy configuration**. NanoKVM fills in the current endpoint and token. Enabling HTTP selects the HTTP endpoint for the generated configuration. Follow the instructions below the selector and merge the server into any existing client configuration.

HTTP sends the key, screen contents and control traffic without encryption. Use HTTPS for connections outside a trusted network or VPN.

## What the MCP API key does

NanoKVM requires `Authorization: Bearer <key>` on every request. Each client sends the key from its settings, an environment variable or a prompt configured in the example. A missing or incorrect key returns HTTP 401 when the endpoint is enabled and reachable. Regenerating the key in **AI → MCP** invalidates the previous one. Update every client that uses it.

Keep the key private. It can grant access to the screen, keyboard and mouse, as well as the optional host-control tools. Keep filled-in examples out of version control. The NanoKVM MCP key is separate from the API key that a model provider such as Z.ai issues to the client.

## Reusable client configuration examples

Replace the example URL with the NanoKVM endpoint and supply your device token as directed for each client.

| Client | Example | Where to add it |
| --- | --- | --- |
| Codex | [TOML](mcp/codex.toml) | Add to the Codex host's `~/.codex/config.toml`. Start Codex with `NANOKVM_MCP_TOKEN` in its environment. After saving the configuration, open a new chat and check `/mcp`. [Codex MCP settings](https://learn.chatgpt.com/docs/extend/mcp?surface=cli#configure-with-configtoml) |
| Claude Desktop | [JSON](mcp/claude-desktop.json) | **Settings → Desktop app → Extensions → Local MCP servers → Edit config**. Put the key after `Bearer ` in `NANOKVM_AUTH_HEADER`. Install Node.js with `npx` on the desktop and restart Claude Desktop. `mcp-remote` runs there and connects to NanoKVM from your network. Remove `--allow-http` when using a trusted HTTPS URL. [Claude Desktop setup](https://modelcontextprotocol.io/docs/2026-07-28/develop/build-server#testing-your-server-with-claude-for-desktop) · [mcp-remote](https://github.com/punkpeye/mcp-remote#custom-headers) |
| OpenCode | [v2 JSON](mcp/opencode.json) · [v1 JSON](mcp/opencode-v1.json) | Merge the matching example into `opencode.json`. Set `NANOKVM_MCP_TOKEN` in OpenCode's environment. [OpenCode MCP settings](https://opencode.ai/docs/mcp-servers/) · [v1 settings](https://opencode.ai/v1/docs/mcp-servers/) · [GLM setup](https://docs.z.ai/devpack/tool/opencode) |
| Cherry Studio | [JSON](mcp/cherry-studio.json) | **Settings → MCP → MCP Servers → Add → Import from JSON**. Replace the key placeholder, enable the server and add it to the Agent that will use it. [MCP settings](https://www.cherryai.com/docs/en/advanced-basic/extensions/mcp/) · [ZhiPu/GLM provider](https://github.com/CherryHQ/cherry-studio/blob/main/docs/website/content/i18n/english/pre-basic/providers/zhipu.md) |
| ZCode by Z.ai | [JSON](mcp/zcode.json) | **Settings → MCP Servers → New → JSON**. Paste the full example with your MCP key. ZCode uses the `Authorization` header for this server. [MCP settings](https://zcode.z.ai/en/docs/mcp-services) · [GLM setup](https://zcode.z.ai/en/docs/configuration) |
| Qwen Code | [JSON](mcp/qwen-code.json) | Add to the user-level `~/.qwen/settings.json`, replace the key placeholder and check `/mcp`. For GLM, configure an OpenAI-compatible model provider separately. [Qwen Code MCP settings](https://qwenlm.github.io/qwen-code-docs/en/users/features/mcp/) · [Model provider settings](https://qwenlm.github.io/qwen-code-docs/en/users/configuration/model-providers/) |
| VS Code (Copilot) | [JSON](mcp/vscode-copilot.json) | Add to the user-level `~/.copilot/mcp-config.json` (or `$COPILOT_HOME/mcp-config.json` if set) and set `NANOKVM_MCP_TOKEN` in the environment where Copilot runs. In a Copilot chat, run **Chat: Open Customizations** and check **MCP Servers**. [Copilot MCP configuration](https://code.visualstudio.com/docs/agents/reference/mcp-configuration#configure-mcp-for-copilot) |
| VS Code (editor-managed) | [JSON](mcp/vscode.json) | Run **MCP: Open User Configuration**. The example uses a password input, so VS Code prompts for the NanoKVM key. [Editor-managed configuration](https://code.visualstudio.com/docs/agents/reference/mcp-configuration#editor-managed-commands) |
| Cursor | [JSON](mcp/cursor.json) | Add to the user-level `~/.cursor/mcp.json` and replace the key placeholder. [Cursor MCP guide](https://cursor.com/guides/coding-agent-mcp) |
| LM Studio | [JSON](mcp/lm-studio.json) | Open **Program → Install → Edit mcp.json** and replace the key placeholder. Select a model that supports tool calls. [LM Studio MCP settings](https://lmstudio.ai/docs/app/mcp) |

**Open WebUI** (self-hosted) uses a form. In the admin **Settings → Integrations → External Tool Servers** section, add an **MCP (Streamable HTTP)** connection, paste the NanoKVM endpoint, select **Bearer** authentication and paste the API key without the `Bearer ` prefix. The Open WebUI server or container needs network access to the NanoKVM. [Open WebUI MCP setup](https://docs.openwebui.com/features/extensibility/mcp/)
