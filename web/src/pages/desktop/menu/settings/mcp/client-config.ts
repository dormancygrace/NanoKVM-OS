export const mcpClients = [
  ['codex', 'Codex'],
  ['claudeDesktop', 'Claude Desktop'],
  ['openCode', 'OpenCode v2'],
  ['openCodeV1', 'OpenCode v1'],
  ['cherryStudio', 'Cherry Studio'],
  ['zcode', 'ZCode (Z.ai / GLM)'],
  ['qwenCode', 'Qwen Code'],
  ['vscodeCopilot', 'VS Code (Copilot)'],
  ['vscode', 'VS Code (editor-managed)'],
  ['cursor', 'Cursor'],
  ['lmStudio', 'LM Studio'],
  ['openWebUi', 'Open WebUI']
] as const;

export type MCPClient = (typeof mcpClients)[number][0];

export function buildClientConfig(client: MCPClient, endpoint: URL, token: string): string {
  const url = endpoint.href;
  const authorization = 'Bearer ' + token;
  const headers = { Authorization: authorization };
  const remote = { url, headers };
  const http = { type: 'http', ...remote };
  const openCode = { type: 'remote', ...remote, oauth: false };
  const json = (value: object) => JSON.stringify(value, null, 2);
  const mcpServers = (server: object) => json({ mcpServers: { nanokvm: server } });

  switch (client) {
    case 'codex':
      return [
        '[mcp_servers.nanokvm]',
        'enabled = true',
        'url = ' + JSON.stringify(url),
        '',
        '[mcp_servers.nanokvm.http_headers]',
        'Authorization = ' + JSON.stringify(authorization)
      ].join('\n');
    case 'claudeDesktop':
      return mcpServers({
        command: 'npx',
        args: [
          '-y',
          'mcp-remote@0.17.4',
          url,
          ...(endpoint.protocol === 'http:' ? ['--allow-http'] : []),
          '--transport',
          'http-only',
          '--header',
          'Authorization:${NANOKVM_AUTH_HEADER}'
        ],
        env: { NANOKVM_AUTH_HEADER: authorization }
      });
    case 'openCode':
      return json({ mcp: { servers: { nanokvm: openCode } } });
    case 'openCodeV1':
      return json({ mcp: { nanokvm: { ...openCode, enabled: true } } });
    case 'cherryStudio':
      return mcpServers({ name: 'NanoKVM', type: 'streamableHttp', baseUrl: url, headers });
    case 'zcode':
      return mcpServers(http);
    case 'qwenCode':
      return mcpServers({ httpUrl: url, headers });
    case 'vscodeCopilot':
      return mcpServers({ ...http, tools: ['*'] });
    case 'vscode':
      return json({ servers: { nanokvm: http } });
    case 'cursor':
    case 'lmStudio':
      return mcpServers(remote);
    case 'openWebUi':
      return ['Server URL: ' + url, 'Auth: Bearer', 'Key: ' + token].join('\n');
  }
}
