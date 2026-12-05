export const mcpClients = [
  ['codex', 'Codex'],
  ['claudeDesktop', 'Claude Desktop'],
  ['openCode', 'OpenCode v2'],
  ['openCodeV1', 'OpenCode v1'],
  ['qwenCode', 'Qwen Code']
] as const;

export type MCPClient = (typeof mcpClients)[number][0];

export function getHttpEndpoint(endpoint: URL, allowed?: boolean, port?: number): URL | undefined {
  // On an HTTP page the browser already has the reachable port, including any port mapping.
  // Older servers have no separate MCP transport switch.
  if (endpoint.protocol === 'http:') return allowed === false ? undefined : endpoint;
  if (!allowed) return undefined;
  const http = new URL(endpoint);
  http.protocol = 'http:';
  http.port = String(port ?? 80);
  return http;
}

export function buildClientConfig(client: MCPClient, endpoint: URL, token: string): string {
  const url = endpoint.href;
  const authorization = 'Bearer ' + token;
  const headers = { Authorization: authorization };
  const remote = { url, headers };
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
    case 'qwenCode':
      return mcpServers({ httpUrl: url, headers });
  }
}
