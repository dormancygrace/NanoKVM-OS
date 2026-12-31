#!/usr/bin/python3
# SPDX-License-Identifier: GPL-3.0-only
"""A WebRTC viewer of the NanoKVM's H.265 stream: webrtc-h265.py URL SECONDS, an API token in NKOS_TOKEN.

Runs with the system's Python, for which apt has GStreamer and websocket. Headless Chrome offers H.265 only with a hardware decoder. GStreamer's webrtcbin takes the stream as the browser
does (ICE, DTLS, SRTP, RTCP reports and NACK) and puts the frames together without decoding them. Prints
{"video": {"frames", "bytes"}, "state"}, as browser.js's step webrtc answers.
"""
import json
import os
import ssl
import sys
import threading
import time

import gi
gi.require_version('Gst', '1.0')
gi.require_version('GstSdp', '1.0')
gi.require_version('GstWebRTC', '1.0')
from gi.repository import GLib, Gst, GstSdp, GstWebRTC  # noqa: E402
import websocket  # noqa: E402

CAPS = ('application/x-rtp,media=video,encoding-name=H265,payload=96,clock-rate=90000,rtcp-fb-nack=true,'
        'rtcp-fb-nack-pli=true,rtcp-fb-ccm-fir=true')


class Viewer:
    def __init__(self, url, token):
        self.frames = self.bytes = 0
        self.error = None
        self.peer = None
        self.lock = threading.Lock()
        self.socket = websocket.create_connection(
            url.replace('https://', 'wss://') + '/api/stream/video?codec=h265', header={'Authorization': f'Bearer {token}'},
            sslopt={'cert_reqs': ssl.CERT_NONE, 'check_hostname': False}, http_no_proxy=['*'])

    def send(self, event, data=''):
        with self.lock:
            self.socket.send(json.dumps({'event': event, 'data': data}))

    def connect(self):
        self.pipeline = Gst.Pipeline.new()
        self.peer = Gst.ElementFactory.make('webrtcbin')
        self.peer.set_property('bundle-policy', GstWebRTC.WebRTCBundlePolicy.MAX_BUNDLE)
        # The address that reaches the NanoKVM: webrtcbin leaves out Docker's own interface.
        self.ice = self.peer.get_property('ice-agent')  # kept: webrtcbin has no reference of its own to spare
        self.ice.emit('add-local-ip-address', self.socket.sock.getsockname()[0])
        self.pipeline.add(self.peer)
        self.peer.connect('on-ice-candidate', lambda _, line, candidate: self.send('video-candidate', json.dumps(
            {'candidate': candidate, 'sdpMLineIndex': line, 'sdpMid': f'video{line}'})))
        self.peer.connect('pad-added', self.receive)
        self.pipeline.set_state(Gst.State.PLAYING)
        self.peer.emit('add-transceiver', GstWebRTC.WebRTCRTPTransceiverDirection.RECVONLY, Gst.Caps.from_string(CAPS))
        self.peer.emit('get-transceiver', 0).set_property('do-nack', True)
        self.peer.emit('create-offer', None, Gst.Promise.new_with_change_func(self.offer))

    def offer(self, promise):
        reply = promise.get_reply()  # holds the offer
        offer = reply.get_value('offer')
        sdp = offer.sdp.as_text()  # webrtcbin takes the offer itself
        self.peer.emit('set-local-description', offer, Gst.Promise.new())
        self.send('video-offer', json.dumps({'type': 'offer', 'sdp': sdp}))

    def receive(self, _, pad):
        if pad.direction != Gst.PadDirection.SRC:
            return
        chain = Gst.parse_bin_from_description(
            'rtph265depay ! h265parse ! video/x-h265,alignment=au ! fakesink name=sink sync=false signal-handoffs=true', True)
        chain.get_by_name('sink').connect('handoff', self.frame)
        self.pipeline.add(chain)
        chain.sync_state_with_parent()
        pad.link(chain.get_static_pad('sink'))

    def frame(self, _, data, __):
        self.frames += 1
        self.bytes += data.get_size()

    def listen(self):
        while True:
            try:
                message = json.loads(self.socket.recv())
            except (websocket.WebSocketException, OSError, ValueError):
                return
            event, data = message.get('event'), message.get('data')
            if event == 'ice-servers' and not self.peer:
                GLib.idle_add(self.connect)
            elif event == 'video-answer':
                _, sdp = GstSdp.SDPMessage.new_from_text(json.loads(data)['sdp'])
                self.peer.emit('set-remote-description', GstWebRTC.WebRTCSessionDescription.new(
                    GstWebRTC.WebRTCSDPType.ANSWER, sdp), Gst.Promise.new())
            elif event == 'video-candidate':
                candidate = json.loads(data)
                self.peer.emit('add-ice-candidate', candidate.get('sdpMLineIndex') or 0, candidate['candidate'])
            elif event == 'video-error':
                self.error = str(data)[:120]

    def heartbeat(self):
        self.send('heartbeat')
        return True


def main():
    url, seconds = sys.argv[1], float(sys.argv[2])
    Gst.init(None)
    loop = GLib.MainLoop()
    viewer = Viewer(url, os.environ['NKOS_TOKEN'])
    threading.Thread(target=viewer.listen, daemon=True).start()
    GLib.timeout_add_seconds(1, viewer.heartbeat)
    GLib.timeout_add(int(seconds * 1000), loop.quit)
    started = time.monotonic()
    loop.run()
    state = viewer.peer.get_property('connection-state').value_nick if viewer.peer else None
    print(json.dumps({'video': {'frames': viewer.frames, 'bytes': viewer.bytes}, 'state': state, 'error': viewer.error,
                      'seconds': round(time.monotonic() - started, 1)}), flush=True)
    viewer.socket.close()
    if viewer.peer:
        viewer.pipeline.set_state(Gst.State.NULL)


if __name__ == '__main__':
    main()
