// SPDX-License-Identifier: GPL-3.0-only
// The browser half of pgo.py record and measure (pgo/README.md): the load a viewer puts on NanoKVM-Server.
// Runs in a tab of the NanoKVM's web interface where someone is signed in (its requests carry that session); the
// recorder serves it on 127.0.0.1 and the tab loads it from the browser console with the line pgo.py prints.
// The tab then asks the recorder for steps (GET /step) and answers each (POST /result) until it is told to stop.
// Nothing here knows a password or a key: the MCP key is read from the device and kept in the tab.
(() => {
  const wss = p => 'wss://' + location.host + p;
  const sleep = ms => new Promise(r => setTimeout(r, ms));
  const api = async (method, path, body, headers = {}) => {
    const r = await fetch(path, {method, headers: Object.assign({'Content-Type': 'application/json'}, headers),
      body: body === undefined ? undefined : JSON.stringify(body)});
    const text = await r.text();
    try { return JSON.parse(text); } catch { return {status: r.status, text: text.slice(0, 300)}; }
  };
  // A ticker in a worker: Chrome slows a hidden tab's own timers to once a second or a minute, a worker's much less.
  const ticker = (ms, tick) => {
    const w = new Worker(URL.createObjectURL(new Blob([`setInterval(() => postMessage(0), ${ms})`], {type: 'text/javascript'})));
    w.onmessage = tick;
    return {stop: () => w.terminate()};
  };
  const ok = (r, what) => { if (!r || r.code !== 0) throw new Error(what + ': ' + JSON.stringify(r).slice(0, 200)); return r; };
  // The streams that run: each ends after its seconds, or earlier at the step stop_streams.
  const live = new Set();
  const until = (secs, end) => { let done = false; const f = () => { if (done) return; done = true; live.delete(f); end(); };
    live.add(f); setTimeout(f, secs * 1000); };

  // --- video ---
  const direct = (codec, secs) => new Promise(res => {
    const s = {frames: 0, bytes: 0, keyframes: 0};
    const ws = new WebSocket(wss('/api/stream/video/direct?codec=' + codec + '&flow=8'));
    ws.binaryType = 'arraybuffer';
    ws.onmessage = e => {
      const d = new DataView(e.data);
      if (d.byteLength === 5 && d.getUint8(0) === 5) return;  // flow window update
      s.frames++; s.bytes += d.byteLength; s.keyframes += d.getUint8(0);
      // The acknowledgement of every fourth frame: type 2 and the frame's timestamp, as the page does.
      if (s.frames % 4 === 0) { const a = new Uint8Array(9); a[0] = 2; a.set(new Uint8Array(e.data, 1, 8), 1); ws.send(a); }
    };
    ws.onclose = e => { s.close = e.code; };
    until(secs, () => { ws.close(); res(s); });
  });
  const mjpeg = async (secs, path = '/api/stream/mjpeg') => {
    const ac = new AbortController(); const s = {bytes: 0};
    until(secs, () => ac.abort());
    try {
      const r = await fetch(path, {signal: ac.signal}); s.status = r.status;
      const rd = r.body.getReader();
      for (;;) { const {done, value} = await rd.read(); if (done) break; s.bytes += value.length; }
    } catch (e) { s.end = e.name; }
    return s;
  };
  const tiles = secs => new Promise(res => {
    const s = {messages: 0, bytes: 0}; const ws = new WebSocket(wss('/api/stream/mjpeg/tiles'));
    ws.binaryType = 'arraybuffer';
    ws.onmessage = e => { s.messages++; s.bytes += e.data.byteLength || 0; };
    ws.onclose = e => { s.close = e.code; };
    until(secs, () => { ws.close(); res(s); });
  });
  const webrtc = (codec, secs, audio) => new Promise(res => {
    const s = {}; const ws = new WebSocket(wss('/api/stream/video?codec=' + codec)); let pc = null;
    const send = (event, data) => ws.send(JSON.stringify({event, data}));
    const v = document.createElement('video'); v.muted = true; v.autoplay = true; v.style.width = '160px';
    document.body.appendChild(v);
    ws.onmessage = async e => {
      const m = JSON.parse(e.data);
      if (m.event === 'ice-servers' && !pc) {
        let ice = []; try { ice = JSON.parse(m.data); } catch {}
        pc = new RTCPeerConnection({iceServers: Array.isArray(ice) ? ice : (ice.iceServers || [])});
        pc.addTransceiver('video', {direction: 'recvonly'}); pc.addTransceiver('audio', {direction: 'recvonly'});
        pc.ontrack = ev => { if (!v.srcObject) v.srcObject = new MediaStream(); v.srcObject.addTrack(ev.track); };
        pc.onicecandidate = ev => { if (ev.candidate) send('video-candidate', JSON.stringify(ev.candidate)); };
        pc.onconnectionstatechange = () => { s.state = pc.connectionState; if (pc.connectionState === 'connected' && audio) send('audio-start', ''); };
        await pc.setLocalDescription(await pc.createOffer()); send('video-offer', JSON.stringify(pc.localDescription));
      } else if (m.event === 'video-answer') await pc.setRemoteDescription(JSON.parse(m.data));
      else if (m.event === 'video-candidate') { try { await pc.addIceCandidate(JSON.parse(m.data)); } catch {} }
      else if (m.event === 'heartbeat') send('heartbeat', '');
      else if (m.event === 'video-error') s.error = String(m.data).slice(0, 120);
    };
    const hb = ticker(1000, () => { if (ws.readyState === 1) send('heartbeat', ''); });
    until(secs, async () => {
      hb.stop();
      if (pc) { const st = await pc.getStats(); st.forEach(r => { if (r.type === 'inbound-rtp') s[r.kind] = {frames: r.framesDecoded, bytes: r.bytesReceived, packets: r.packetsReceived}; }); pc.close(); }
      ws.close(); v.remove(); res(s);
    });
  });
  // The USB audio on its own (/api/stream/audio).
  const audio = secs => new Promise(res => {
    const s = {}; const ws = new WebSocket(wss('/api/stream/audio')); let pc = null;
    const send = (event, data) => ws.send(JSON.stringify({event, data}));
    ws.onmessage = async e => {
      const m = JSON.parse(e.data);
      if (m.event === 'ice-servers' && !pc) {
        let ice = m.data; try { if (typeof ice === 'string') ice = JSON.parse(ice); } catch {}
        pc = new RTCPeerConnection({iceServers: Array.isArray(ice) ? ice : ((ice && ice.iceServers) || [])});
        pc.addTransceiver('audio', {direction: 'recvonly'});
        pc.onicecandidate = ev => { if (ev.candidate) send('candidate', ev.candidate.toJSON()); };
        await pc.setLocalDescription(await pc.createOffer()); send('offer', {type: pc.localDescription.type, sdp: pc.localDescription.sdp});
      } else if (m.event === 'answer') await pc.setRemoteDescription(typeof m.data === 'string' ? JSON.parse(m.data) : m.data);
      else if (m.event === 'candidate') { try { await pc.addIceCandidate(typeof m.data === 'string' ? JSON.parse(m.data) : m.data); } catch {} }
      else if (m.event === 'error') s.error = String(m.data).slice(0, 120);
    };
    until(secs, async () => {
      if (pc) { const st = await pc.getStats(); st.forEach(r => { if (r.type === 'inbound-rtp') s.packets = r.packetsReceived; }); pc.close(); }
      ws.close(); res(s);
    });
  });

  // --- input (/api/ws): an absolute pointer every 16 ms, the wheel, a click every 2 s, Shift taps ---
  const input = {ws: null, lease: '', timer: null, reports: 0, keyboard: true};
  const inputStart = () => new Promise(res => {
    const ws = new WebSocket(wss('/api/ws')); ws.binaryType = 'arraybuffer'; input.ws = ws; input.reports = 0; input.control = [];
    ws.onclose = e => { input.control.push({t: Math.round(performance.now()), closed: e.code}); if (input.ws === ws) inputHalt(); };
    ws.onmessage = e => {
      if (typeof e.data !== 'string') return;
      try {
        const m = JSON.parse(e.data);
        if (m.type === 'control') {
          const d = JSON.parse(m.data);
          // Control can move to another session: the lease is this socket's only while it has control.
          input.lease = d.enabled ? d.lease : '';
          input.control.push({t: Math.round(performance.now()), enabled: !!d.enabled});
          res(input.lease);
        }
      } catch {}
    };
    ws.onopen = () => {
      let t = 0;
      input.timer = ticker(16, () => {
        // Only while this socket is open and holds control: a report counts once it is sent.
        if (ws.readyState !== 1 || !input.lease) return;
        t++;
        const x = Math.round(16384 + 9000 * Math.cos(t / 40)), y = Math.round(16384 + 6000 * Math.sin(t / 40));
        ws.send(new Uint8Array([2, (t % 120 === 60) ? 1 : 0, x & 255, x >> 8, y & 255, y >> 8, (t % 90 === 0) ? 1 : 0, 0]));
        input.reports++;
        if (t % 30 === 0) ws.send(new Uint8Array([0]));
        if (input.keyboard && t % 12 === 0) ws.send(new Uint8Array([1, 2, 0, 0, 0, 0, 0, 0, 0]));
        if (input.keyboard && t % 12 === 2) ws.send(new Uint8Array([1, 0, 0, 0, 0, 0, 0, 0, 0]));
      });
    };
    setTimeout(() => res(input.lease), 3000);
  });
  // The producer stops: its worker timer and its socket (no report is sent after this returns).
  const inputHalt = () => { if (input.timer) input.timer.stop(); input.timer = null; };
  const inputStop = () => {
    inputHalt();
    // Control lost while it ran (another session took it, or the socket closed): the input did not all arrive.
    const lost = (input.control || []).slice(1).some(e => e.closed !== undefined || !e.enabled);
    if (input.ws) input.ws.close(); input.ws = null; input.lease = '';
    return {reports: input.reports, lost};
  };
  const paste = async text => {
    input.keyboard = false; await sleep(80);
    const r = await api('POST', '/api/hid/paste', {content: text, langue: 'en', speed: ''}, {'x-nanokvm-input-lease': input.lease || ''});
    await sleep(300); input.keyboard = true;
    return Object.assign({}, r, {control: (input.control || []).slice(-6)});
  };

  // --- virtual media ---
  const browserMount = {ws: null, reads: 0, bytes: 0};
  const mountFromBrowser = (src, name, size) => new Promise(res => {
    const ws = new WebSocket(wss('/api/storage/remote/connect')); ws.binaryType = 'arraybuffer';
    browserMount.ws = ws; browserMount.reads = 0; browserMount.bytes = 0;
    ws.onopen = () => ws.send(JSON.stringify({type: 'open', name, size}));
    ws.onmessage = async e => {
      if (typeof e.data !== 'string') return;
      const m = JSON.parse(e.data);
      if (m.type === 'read') {
        const r = await fetch(src, {headers: {Range: 'bytes=' + m.offset + '-' + (m.offset + m.length - 1)}});
        const data = new Uint8Array(await r.arrayBuffer());
        const out = new Uint8Array(4 + data.length); new DataView(out.buffer).setUint32(0, m.id, false); out.set(data, 4);
        ws.send(out); browserMount.reads++; browserMount.bytes += data.length;
      } else if (m.type === 'mounted') res({mounted: m.size});
      else if (m.type === 'error') res({error: m.message});
    };
    setTimeout(() => res({error: 'timeout'}), 30000);
  });

  // --- MCP, the agent, screen text ---
  const mcp = {key: '', id: 0, session: ''};
  const mcpCall = async (method, params) => {
    const h = {'Content-Type': 'application/json', 'Accept': 'application/json, text/event-stream', 'Authorization': 'Bearer ' + mcp.key};
    if (mcp.session) h['Mcp-Session-Id'] = mcp.session;
    const body = {jsonrpc: '2.0', method, params: params || {}};
    if (!method.startsWith('notifications/')) body.id = ++mcp.id;
    const r = await fetch('/api/mcp', {method: 'POST', headers: h, body: JSON.stringify(body)});
    const sid = r.headers.get('Mcp-Session-Id'); if (sid) mcp.session = sid;
    const text = await r.text();
    return {status: r.status, error: /"isError":true/.test(text)};
  };
  // An agent chat: the prompts one after the other in one session (session: an earlier one's id, to resume it);
  // cancel: send message.cancel that many seconds after the first prompt. Closing the chat ends the agent's process.
  const agent = ({prompts, session, cancel, secs}) => new Promise(res => {
    const sid = session || crypto.randomUUID(); const s = {session: sid, runs: 0, events: 0, tools: []};
    const ws = new WebSocket(wss('/api/agent/ws?session_id=' + sid));
    let left = prompts.slice();
    const next = () => {
      if (!left.length) { ws.close(); res(s); return; }
      ws.send(JSON.stringify({id: crypto.randomUUID(), session_id: sid, type: 'message.send',
        payload: {content: left.shift(), max_steps: 6, max_runtime_ms: 120000}}));
      if (cancel && s.runs === 0) setTimeout(() => ws.send(JSON.stringify({id: '', session_id: sid, type: 'message.cancel', payload: {}})), cancel * 1000);
    };
    ws.onopen = next;
    ws.onmessage = e => {
      let m; try { m = JSON.parse(e.data); } catch { return; }
      s.events++;
      if (m.type === 'tool.call') s.tools.push(m.payload && m.payload.name);
      if (m.type === 'error') s.error = JSON.stringify(m.payload).slice(0, 200);
      if (m.type === 'typing.stop') { s.runs++; next(); }
    };
    setTimeout(() => { ws.close(); s.timeout = true; res(s); }, secs * 1000);
  });

  // The steps the recorder may ask for. Each returns what it saw, for the run's record.
  const steps = {
    api: ({method, path, body}) => api(method, path, body),
    sleep: async ({secs}) => { await sleep(secs * 1000); return {}; },
    codec: async ({codec}) => {
      ok(await api('POST', '/api/vm/video', {type: codec === 'h264' ? 1 : 2}), 'video type');
      ok(await api('POST', '/api/stream/state', {codec}), 'stream codec');
      return {};
    },
    transport: async ({transport}) => ok(await api('POST', '/api/vm/video', {transport}), 'transport'),
    direct: ({codec, secs}) => direct(codec, secs),
    webrtc: ({codec, secs, audio}) => webrtc(codec, secs, !!audio),
    mjpeg: ({secs}) => mjpeg(secs),
    // The USB camera's pictures, as the Camera page shows them (GET /api/camera/mjpeg).
    camera_mjpeg: ({secs}) => mjpeg(secs, '/api/camera/mjpeg'),
    tiles: ({secs}) => tiles(secs),
    audio: ({secs}) => audio(secs),
    // Several of the above at once: {parallel: [{step, ...args}, ...]}.
    parallel: async ({parallel}) => Promise.all(parallel.map(s => run(s))),
    stop_streams: async () => { const n = live.size; [...live].forEach(f => f()); return {stopped: n}; },
    input_start: async () => ({lease: !!(await inputStart())}),
    input_stop: async () => inputStop(),
    paste: async ({text}) => paste(text),
    mount_from_browser: ({src, name, size}) => mountFromBrowser(src, name, size),
    unmount_from_browser: async () => { if (browserMount.ws) browserMount.ws.close(); browserMount.ws = null; return {reads: browserMount.reads, bytes: browserMount.bytes}; },
    mcp_start: async () => {
      ok(await api('POST', '/api/mcp/config', {enabled: true}), 'mcp enable');
      const c = (await api('GET', '/api/mcp/config')).data || {}; mcp.key = c.apiKey || ''; mcp.session = '';
      await mcpCall('initialize', {protocolVersion: '2025-06-18', capabilities: {}, clientInfo: {name: 'pgo', version: '1'}});
      await mcpCall('notifications/initialized');
      return {key: !!mcp.key};
    },
    mcp_tool: async ({name, args}) => mcpCall('tools/call', {name, arguments: args || {}}),
    mcp_stop: async () => { mcp.key = ''; return ok(await api('POST', '/api/mcp/config', {enabled: false}), 'mcp disable'); },
    agent: args => agent(args),
  };
  const run = async s => {
    const f = steps[s.step];
    if (!f) throw new Error('unknown step ' + s.step);
    return f(s);
  };

  const recorder = window.__pgoRecorder;
  // One copy per tab: a copy loaded earlier (without a reload) stops at its next step, or it would take steps meant
  // for this one and miss streams this one started.
  const generation = window.__pgoGeneration = (window.__pgoGeneration || 0) + 1;
  // Whatever this copy still runs (input, streams, a browser mount) ends with it.
  const shutdown = why => {
    inputStop(); [...live].forEach(f => f());
    if (browserMount.ws) browserMount.ws.close(); browserMount.ws = null;
    console.log('pgo: ' + why);
  };
  (async () => {
    for (;;) {
      if (window.__pgoGeneration !== generation) return shutdown('replaced by a newer copy');
      let s;
      let r;
      try { r = await fetch(recorder + '/step', {cache: 'no-store'}); } catch { await sleep(2000); continue; }
      // Refused: another run's token (this copy is stale) or another origin. Stop, do not spin.
      if (!r.ok) return shutdown('the recorder refused this tab (' + r.status + '): load the new console line');
      try { s = await r.json(); } catch { await sleep(2000); continue; }
      if (s.step === 'stop') return shutdown('done');
      if (s.step === 'wait') continue;  // the recorder held the request (long poll): ask again at once
      // Steps run side by side (a stream while the host reads a drive); the recorder orders what must be ordered.
      run(s).then(result => ({result, error: null}), e => ({result: null, error: String(e && e.message || e)}))
        .then(r => fetch(recorder + '/result', {method: 'POST', body: JSON.stringify(Object.assign({id: s.id}, r))}).catch(() => {}));
    }
  })();
  console.log('pgo: connected to ' + recorder);
})();
