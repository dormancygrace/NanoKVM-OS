#!/usr/bin/env python3
"""A stand-in for `zeroclaw acp` in agent_lifecycle_test: the Agent Client Protocol on standard input and output.
run.sh installs it as FIXTURES/zeroclaw; the test writes the mode to FIXTURES/zeroclaw.mode before each start:
  ok        answers each prompt after 0.3 s with one piece of text
  cancel    answers a prompt only when session/cancel comes (stopReason cancelled)
  nocancel  never answers a prompt and ignores session/cancel
  noread    stops reading standard input after session/new
  noexit    never answers a prompt; ignores EOF and SIGTERM (only SIGKILL ends it)
Every start appends "PID MODE" to FIXTURES/zeroclaw.pids."""
import json
import os
import signal
import sys
import time

mode = open(sys.argv[0] + '.mode').read().strip()
with open(sys.argv[0] + '.pids', 'a') as f:
    f.write(f'{os.getpid()} {mode}\n')
if mode == 'noexit':
    signal.signal(signal.SIGTERM, signal.SIG_IGN)
running = None


def send(obj):
    sys.stdout.write(json.dumps(obj) + '\n')
    sys.stdout.flush()


for line in sys.stdin:
    msg = json.loads(line)
    method, ident = msg.get('method'), msg.get('id')
    if method == 'initialize':
        send({'jsonrpc': '2.0', 'id': ident, 'result': {}})
    elif method in ('session/new', 'session/load'):
        send({'jsonrpc': '2.0', 'id': ident, 'result': {'sessionId': 'fake-session'}})
        if mode == 'noread':
            while True:
                time.sleep(3600)
    elif method == 'session/prompt':
        running = ident
        if mode == 'ok':
            time.sleep(0.3)
            send({'jsonrpc': '2.0', 'method': 'session/update',
                  'params': {'update': {'sessionUpdate': 'agent_message_chunk', 'content': {'text': 'hi'}}}})
            send({'jsonrpc': '2.0', 'id': ident, 'result': {'stopReason': 'end_turn'}})
            running = None
    elif method == 'session/cancel':
        if mode == 'cancel' and running is not None:
            send({'jsonrpc': '2.0', 'id': running, 'result': {'stopReason': 'cancelled'}})
            running = None
if mode == 'noexit':
    while True:
        time.sleep(3600)
