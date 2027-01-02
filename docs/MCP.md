# Connect an MCP client to NanoKVM

1. In the NanoKVM web interface, open **AI → MCP** and enable **Remote control MCP**.
2. Keep HTTPS if the client trusts the device certificate and the address matches a name on the certificate. For a trusted LAN or VPN, you can enable **Allow MCP over HTTP**. HTTP is off by default. When the web interface uses HTTPS, the switch only opens `/api/mcp` on the HTTP listener. It also controls MCP access on devices where plain HTTP was enabled for the entire web server.
3. Under **Client setup**, choose your application and select **Copy configuration**. NanoKVM fills in the current endpoint and token. Enabling HTTP selects the HTTP endpoint for the generated configuration. Follow the instructions below the selector and merge the server into any existing client configuration.

The web setting takes effect immediately. If you edit `/etc/nkos/mcp.json` directly, restart `nanokvm-app` to reload the listener setting.

HTTP sends the key, screen contents and control traffic without encryption. Use HTTPS for connections outside a trusted network or VPN.

## What the MCP API key does

NanoKVM requires `Authorization: Bearer <key>` on every request. Each client sends the key from its settings or an environment variable configured in the example. A missing or incorrect key returns HTTP 401 when the endpoint is enabled and reachable. Regenerating the key in **AI → MCP** invalidates the previous one. Update every client that uses it.

Keep the key private. It can grant access to the screen, keyboard and mouse, as well as the optional host-control tools. Keep filled-in examples out of version control. The NanoKVM MCP key is separate from the API key that a model provider such as Z.ai issues to the client.

## Computer's log

`computer_log` reads the [computer's own log](COMPUTER-LOG.md), which may hold what a program should not have written there. It is off for MCP clients and for the ZeroClaw agent until an administrator allows it in **AI → Tools**. Lines that look like they hold a secret are hidden, and a search does not find them.

## USB camera picture

`camera_snapshot` takes one JPEG with a USB camera plugged into the NanoKVM. The camera shows the room around the computer, so MCP clients do not get this tool until an administrator allows it in **AI → Tools → USB camera**. The ZeroClaw agent asks in the chat before each picture unless the tool is set otherwise there.

- With the camera's [watermark](VIDEO.md#watermark) on, the picture is the one the camera page shows: watermarked, at the size the camera is set to (at most 1920 × 1080), encoded at `quality` (20–99, default 80).
- With the watermark off, it is the camera's own MJPEG picture, and `quality` does not apply. A camera that sends its own H.264 gives no single pictures; choose MJPEG on the camera page or turn the watermark on.
- A camera that is not capturing starts for the picture and gives it after about a second, once its exposure has settled; it stops a few seconds later unless something else watches it. `timeoutMs` (3000–30000, default 10000) limits the wait.

## Reusable client configuration examples

Replace the example URL with the NanoKVM endpoint and supply your device token as directed for each client.

| Client | Example | Where to add it |
| --- | --- | --- |
| Codex | [TOML](mcp/codex.toml) | Add to the Codex host's `~/.codex/config.toml`. Start Codex with `NANOKVM_MCP_TOKEN` in its environment. After saving the configuration, open a new chat and check `/mcp`. [Codex MCP settings](https://learn.chatgpt.com/docs/extend/mcp?surface=cli#configure-with-configtoml) |
| Claude Desktop | [JSON](mcp/claude-desktop.json) | **Settings → Desktop app → Extensions → Local MCP servers → Edit config**. Put the key after `Bearer ` in `NANOKVM_AUTH_HEADER`. Install Node.js with `npx` on the desktop and restart Claude Desktop. `mcp-remote` runs there and connects to NanoKVM from your network. For an explicitly enabled HTTP endpoint, add `--allow-http` to the bridge arguments. [Claude Desktop setup](https://modelcontextprotocol.io/docs/2026-07-28/develop/build-server#testing-your-server-with-claude-for-desktop) · [mcp-remote](https://github.com/punkpeye/mcp-remote#custom-headers) |
| OpenCode | [v2 JSON](mcp/opencode.json) · [v1 JSON](mcp/opencode-v1.json) | Merge the matching example into `opencode.json`. Set `NANOKVM_MCP_TOKEN` in OpenCode's environment. [OpenCode MCP settings](https://opencode.ai/docs/mcp-servers/) · [v1 settings](https://opencode.ai/v1/docs/mcp-servers/) · [GLM setup](https://docs.z.ai/devpack/tool/opencode) |
| Qwen Code | [JSON](mcp/qwen-code.json) | Add to the user-level `~/.qwen/settings.json`, replace the key placeholder and check `/mcp`. For GLM, configure an OpenAI-compatible model provider separately. [Qwen Code MCP settings](https://qwenlm.github.io/qwen-code-docs/en/users/features/mcp/) · [Model provider settings](https://qwenlm.github.io/qwen-code-docs/en/users/configuration/model-providers/) |
