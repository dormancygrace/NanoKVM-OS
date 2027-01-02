// Local sample data for the settings pages. Do not record arbitrary form
// submissions: in particular, passwords, uploaded files and keys are ignored.
const service = { installed: false, enabled: false, running: false, foreign: false };
const ports = [{ device: '/dev/ttyS1', present: true, owner: '', hold: '', external: '' }];
const notice = { enabled: false, state: 'never', updates: [] };
const trial = {
  enabled: false,
  unavailable: 'unsupported',
  state: 'none',
  remaining: 0,
  last: '',
  lastId: '',
  bootFilesFailed: false,
  failedKernel: '',
  settingsStay: false
};
const software = {
  installed: ['nanokvm', 'nanokvm-web', 'nanokvm-release'].map((name) => ({
    name,
    version: '5.4.0-r0',
    removalBlocked: 'system'
  })),
  operation: { state: 'idle' },
  indexes: { state: 'fresh', repositories: 3, cached: 3 }
};
const idle = { state: 'ok' };
const diagnostics = {
  collectedAt: Date.now(),
  versions: { application: '5.4.0', kernel: 'Linux', modules: idle, boot: idle, packages: [] },
  services: [{ name: 'nanokvm', state: 'running' }],
  video: {
    enabled: true,
    signal: true,
    input: '1920 × 1080',
    output: '1920 × 1080',
    measuredFps: '60',
    edidState: 'configured',
    state: 'ok'
  },
  usb: { role: 'gadget', selected: ['keyboard', 'relative', 'absolute', 'disk'], binding: idle },
  apk: idle,
  firewall: { state: 'disabled', hookChains: [] }
};
const wifi = {
  enabled: true,
  supported: true,
  connected: false,
  model: 'AIC8801',
  bands: ['2.4', '5'],
  preferredBand: '5',
  band: '',
  ssid: '',
  busy: false,
  error: '',
  apMode: false,
  accessPoint: false
};
const settings: Record<string, object> = {
  '/api/network/wifi': wifi,
  '/api/network/wifi/enabled': wifi,
  '/api/network/wifi/band-preference': wifi,
  '/api/network/wifi/standards': { supported: true, wifi5: true, wifi6: false },
  '/api/network/wifi/saved': [],
  '/api/network/wifi/country': {
    country: '00',
    active: '00',
    supported: ['00', 'DE', 'FR', 'GB', 'IL', 'US']
  },
  '/api/network/wifi/ap': {
    enabled: false,
    running: false,
    ssid: 'Demo',
    subnet: '192.0.2.0/24',
    channel: 0,
    dns: [],
    deviceDns: [],
    stations: [],
    band: '2.4',
    internet: false,
    hidden: false,
    passwordSet: false
  },
  '/api/network/gateway': {
    preferred: 'auto',
    routes: [{ interface: 'eth0', gateway: '192.0.2.1', metric: 10, demoted: false }]
  },
  '/api/network/dns': { mode: 'dhcp', servers: ['192.0.2.1'] },
  '/api/network/ipv6': { supported: true, enabled: false, active: false, addresses: [] },
  '/api/network/ethernet': {
    enabled: true,
    adminUp: true,
    linkUp: true,
    mode: 'dhcp',
    interface: 'eth0',
    address: '192.0.2.10',
    subnetMask: '255.255.255.0',
    gateway: '192.0.2.1',
    vlanEnabled: false,
    vlanId: 1,
    linkMode: 'auto',
    linkSpeed: 100,
    linkDuplex: 'full',
    currentAddress: '192.0.2.10/24'
  },
  '/api/network/ethernet/gateway-check': {
    enabled: false,
    carrier: true,
    host: '',
    gateway: '192.0.2.1',
    method: 'ping',
    demoted: false,
    wifi: false
  },
  '/api/network/firewall': {
    config: { enabled: false, rules: [], serviceSources: [] },
    peer: '192.0.2.20',
    management: null,
    recovery: false
  },
  '/api/network/firewall/active': { rules: null },
  '/api/network/wifi/scan': [
    { ssid: 'Demo Wi-Fi', signal: -51, security: 'open', band: '5', bssid: '02:00:00:00:00:10' }
  ],
  '/api/vm/bluetooth': {
    available: true,
    enabled: false,
    loaded: true,
    version: '5.0',
    devices: []
  },
  '/api/vm/date-time': {
    now: Date.now(),
    synchronized: true,
    daemon: 'chronyd',
    zones: ['UTC', 'America/New_York', 'Europe/Berlin', 'Asia/Jerusalem', 'Asia/Tokyo'],
    config: { servers: ['pool.ntp.org'], timezone: 'UTC', format: '24h', dateFormat: 'auto' }
  },
  '/api/vm/ssh/enable': { enabled: true },
  '/api/vm/ssh/disable': { enabled: false },
  '/api/network/firewall/services': { rules: [], sources: [], failed: false },
  '/api/network/webrtc': {
    stunMode: 'off',
    stun: [],
    defaultStun: [],
    turn: { address: '', username: '', hasCredential: false },
    dtlsCipher: 'aes-gcm'
  },
  '/api/vm/mdns': { enabled: true },
  '/api/vm/atx': { enabled: false, leds: true, available: true, default: true, board: 'PCIE' },
  '/api/vm/oled': { enabled: false, available: false, sleep: 0 },
  '/api/vm/terminal/sessions': { sessions: [] },
  '/api/serial/ports': { ports },
  '/api/vm/serial-console': {
    serialNumber: 'DEMO',
    port: '/dev/ttyGS0',
    script: { path: '', available: false },
    disk: { file: '', available: false, attached: false, stale: false }
  },
  '/api/hid/backend': {
    backend: 'gadget',
    device: '',
    state: 'ready',
    address: 0,
    baud: 9600,
    bauds: [9600, 115200],
    keyboardMaxUsage: 255,
    responseTimeoutMs: 100,
    lastError: '',
    chip: null,
    ports,
    capabilities: {
      backend: 'gadget',
      keyboard: true,
      keyboardMaxUsage: 255,
      relativeMouse: true,
      absoluteMouse: true,
      mouseButtons: 5,
      wheel: true,
      keyboardLeds: true
    }
  },
  '/api/vm/input-region': { enabled: false, regions: [] },
  '/api/vm/video/watermark': {
    enabled: false,
    margin: 8,
    design: '',
    blocks: [],
    refWidth: 1920,
    maxWidth: 800,
    maxHeight: 400,
    maxArea: 320000,
    maxBlocks: 4,
    maxBytes: 1000000,
    missing: 0
  },
  '/api/vm/screen/text/settings': {
    enabled: false,
    installed: false,
    languages: [{ name: 'latin', installed: false }],
    changing: false
  },
  '/api/vm/diagnostics': diagnostics,
  '/api/vm/cpu-frequency': {
    supported: true,
    running: 1000,
    target: 1000,
    options: [800, 1000, 1100],
    applyAtBoot: false
  },
  '/api/vm/ssh/port': { port: 22 },
  '/api/vm/ssh': { enabled: false, rescue: false, passwordRequired: false },
  '/api/vm/ssh/keys': { keys: [], unsupported: 0, keysOnly: false },
  '/api/vm/web-ports': { http: 80, https: 443, tls: true },
  '/api/vm/tls': {
    enabled: true,
    custom: false,
    source: 'generated',
    certFile: '',
    keyFile: '',
    pending: false
  },
  '/api/vm/schedule': { tasks: [], other: [], crond: true },
  '/api/system/recovery': { available: true, status: { state: 'idle' } },
  '/api/os/update/notice': notice,
  '/api/os/update/trial': trial,
  '/api/os/update': {
    installed: { version: '5.4.0' },
    apk: { state: 'idle', reboot: false, kernel: 'Linux' },
    notice,
    trial,
    channel: { channel: 'stable', available: false }
  },
  '/api/os/update/software': software,
  '/api/os/update/software/status': software,
  '/api/os/update/software/search': { packages: software.installed },
  '/api/os/update/software/index-schedule': {
    schedule: { enabled: false, time: '03:00' },
    timezone: 'UTC'
  },
  '/api/files/available': { available: true, card: false },
  '/api/files/job': { state: 'none' },
  '/api/files': {
    path: '.',
    entries: [],
    offset: 0,
    next: false,
    free: 23000 * 2 ** 20,
    total: 30000 * 2 ** 20,
    truncated: false
  },
  '/api/bmc/status': {
    redfish: false,
    ipmi: false,
    ipmiRunning: false,
    username: 'admin',
    passwordSet: false,
    ipmiPort: 623,
    holdSeconds: 5,
    powerLedConnected: true,
    virtualMedia: true,
    discovery: true,
    sol: false,
    solPort: '/dev/ttyS1',
    solBaud: 115200
  },
  '/api/rustdesk/status': {
    running: false,
    has_password: false,
    id: '',
    version: 'Demo',
    config: {
      service_enabled: false,
      use_official_id_server: true,
      rendezvous_server: '',
      relay_server: '',
      server_key: '',
      password_mode: 'temporary',
      max_clients: 1
    }
  },
  '/api/notify/config': {
    language: 'en',
    languages: ['en'],
    channels: [],
    templates: [],
    messages: [],
    commonVars: [],
    types: [],
    events: [],
    providers: []
  },
  '/api/computer-log/settings': {
    mode: 'both',
    agent: 'ok',
    level: 6,
    port: 514,
    senders: ['192.0.2.20'],
    usb: true,
    listening: true,
    error: '',
    counts: { received: 6, unimportant: 12, refused: 0, refusedFrom: '', lastAt: 0 },
    save: true,
    canDetect: true,
    saveError: '',
    saved: [
      { id: `${Date.now() - 40000}-panic`, kind: 'panic', time: Date.now() - 40000, bytes: 41230 }
    ],
    addresses: [
      { interface: 'eth0', address: '192.0.2.10', mac: '02:00:5e:00:53:10' },
      { interface: 'usb0', address: '10.213.77.1', mac: '02:00:5e:00:53:11' }
    ]
  },
  '/api/stream/rtsp': {
    enabled: false,
    port: 8554,
    path: 'live',
    cameraPath: 'camera',
    username: '',
    password: '',
    running: false,
    error: '',
    streaming: false
  },
  '/api/auth/oidc/link': {},
  '/api/auth/external': {
    ldap: {
      enabled: false,
      server: '',
      port: 636,
      security: 'ldaps',
      ca: '',
      skipVerify: false,
      bindDn: '',
      bindPasswordSet: false,
      baseDn: '',
      userFilter: '(uid={username})',
      groupAttribute: 'memberOf',
      groupBase: '',
      groupFilter: '',
      roles: { admin: [], user: [], viewer: [], otherwise: '' }
    },
    oidc: {
      enabled: false,
      name: '',
      issuer: '',
      clientId: '',
      clientSecretSet: false,
      ca: '',
      scopes: 'openid profile email',
      usernameClaim: 'preferred_username',
      groupsClaim: 'groups',
      roles: { admin: [], user: [], viewer: [], otherwise: '' }
    },
    redirectUri: 'https://nanokvm.local/api/auth/oidc/callback'
  },
  '/api/stream/recorder': {
    enabled: false,
    held: false,
    state: 'off',
    error: '',
    capacity: 67108864,
    limit: 0,
    used: 0,
    bytes: 0,
    clips: [],
    save_crashes: false,
    can_detect: false,
    saving: false,
    save_error: '',
    saved: []
  },
  '/api/vnc': {
    enabled: false,
    port: 5900,
    username: 'vnc',
    password: '',
    layout: 'en',
    layouts: ['en'],
    running: false,
    error: '',
    problem: '',
    problemAddress: '',
    viewers: []
  },
  '/api/camera': { present: false, enabled: false, devices: [] },
  '/api/extensions/acme/status': service,
  '/api/extensions/vpn/versions': {},
  '/api/agent/model/config': { model: '', api_base: '', key_set: false },
  '/api/agent/runtime/status': {
    ready: false,
    installed: false,
    installing: false,
    model_configured: false,
    status: 'off',
    control_mode: 'off',
    transitioning: false
  },
  '/api/agent/sessions': [],
  '/api/mcp/config': { enabled: false, apiKey: '', controlMode: 'off', transitioning: false },
  '/api/ai/tools': { tools: [] }
};

export function setting(path: string, body: Record<string, unknown>) {
  if (!Object.prototype.hasOwnProperty.call(settings, path)) return;
  const row = settings[path];
  const target = path === '/api/vm/date-time' && 'config' in row ? (row.config as object) : row;
  if (path === '/api/vm/ssh/enable' || path === '/api/vm/ssh/disable')
    Object.assign(settings['/api/vm/ssh'], row);
  if (path === '/api/os/update/software/index-schedule' && 'schedule' in row)
    Object.assign(row.schedule as object, body);
  for (const [key, value] of Object.entries(body)) {
    if (
      Object.prototype.hasOwnProperty.call(target, key) &&
      ['boolean', 'number', 'string'].includes(typeof value) &&
      !/(password|credential|key|token)/i.test(key)
    )
      Object.assign(target, { [key]: value });
  }
  return row;
}
