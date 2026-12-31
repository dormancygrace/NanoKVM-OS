#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The model provider of the emulated NanoKVM's agent: openai.py DIRECTORY ADDRESS.

It answers api.openai.com's Responses API over HTTPS inside the test's private network, with the certificate and the
authority it makes in DIRECTORY (ca.pem, for the emulated device alone), so that ZeroClaw runs its own provider, TLS
and streaming code. The answers are fixed: a question about the screen takes a screenshot first, then text comes in
pieces as from a model.
"""
import http.server
import json
from pathlib import Path
import ssl
import subprocess
import sys
import time
import uuid

HOST = 'api.openai.com'
TEXT = {
    True: 'The screen shows a moving test picture: coloured bars across the whole width, a counter in the upper left '
          'corner and a gradient that shifts from frame to frame. There is no window and no dialog that waits for input.',
    False: 'Hello from your NanoKVM today.',
}


def certificates(directory):
    def openssl(*args):
        subprocess.run(['openssl', *args], cwd=directory, check=True, capture_output=True)
    openssl('req', '-x509', '-newkey', 'rsa:2048', '-nodes', '-days', '2', '-keyout', 'ca.key', '-out', 'ca.pem',
            '-subj', '/CN=NanoKVM PGO test authority')
    openssl('req', '-newkey', 'ec', '-pkeyopt', 'ec_paramgen_curve:P-256', '-nodes', '-keyout', 'key.pem', '-out',
            'request.pem', '-subj', f'/CN={HOST}')
    (directory / 'extensions').write_text(f'subjectAltName=DNS:{HOST}\nbasicConstraints=CA:FALSE\n')
    openssl('x509', '-req', '-in', 'request.pem', '-CA', 'ca.pem', '-CAkey', 'ca.key', '-CAcreateserial', '-days', '2',
            '-extfile', 'extensions', '-out', 'cert.pem')


def turn(request):
    """The output items of the answer: a call of the screenshot tool or a text."""
    items = request.get('input') if isinstance(request.get('input'), list) else []
    asked = max((i for i, item in enumerate(items) if item.get('role') == 'user'), default=0)
    question = json.dumps(items[asked:asked + 1]).lower()
    about_screen = 'screen' in question
    done = any(item.get('type') == 'function_call_output' for item in items[asked:])
    tool = next((t['name'] for t in request.get('tools') or [] if t.get('name', '').endswith('screenshot')), None)
    if 'screenshot' in question and tool and not done:
        return [{'type': 'function_call', 'id': f'fc_{uuid.uuid4().hex}', 'call_id': f'call_{uuid.uuid4().hex[:24]}',
                 'name': tool, 'arguments': '{}', 'status': 'completed'}]
    return [{'type': 'message', 'id': f'msg_{uuid.uuid4().hex}', 'role': 'assistant', 'status': 'completed',
             'content': [{'type': 'output_text', 'text': TEXT[about_screen], 'annotations': []}]}]


def events(output, response):
    yield 'response.created', {'response': response | {'status': 'in_progress', 'output': []}}
    yield 'response.in_progress', {'response': response | {'status': 'in_progress', 'output': []}}
    for index, item in enumerate(output):
        at = {'output_index': index, 'item_id': item['id']}
        if item['type'] == 'function_call':
            yield 'response.output_item.added', {'output_index': index, 'item': item | {'arguments': '', 'status': 'in_progress'}}
            yield 'response.function_call_arguments.delta', at | {'delta': item['arguments']}
            yield 'response.function_call_arguments.done', at | {'arguments': item['arguments']}
        else:
            part = item['content'][0]
            at |= {'content_index': 0}
            yield 'response.output_item.added', {'output_index': index, 'item': item | {'content': [], 'status': 'in_progress'}}
            yield 'response.content_part.added', at | {'part': part | {'text': ''}}
            for word in part['text'].split(' '):
                yield 'response.output_text.delta', at | {'delta': word + ' '}
            yield 'response.output_text.done', at | {'text': part['text']}
            yield 'response.content_part.done', at | {'part': part}
        yield 'response.output_item.done', {'output_index': index, 'item': item}
    yield 'response.completed', {'response': response}


class Handler(http.server.BaseHTTPRequestHandler):
    protocol_version = 'HTTP/1.1'

    def do_POST(self):
        request = json.loads(self.rfile.read(int(self.headers['Content-Length'])))
        if self.path != '/v1/responses':
            self.send_error(404)
            return
        time.sleep(1)  # the model's first token
        output = turn(request)
        response = {'id': f'resp_{uuid.uuid4().hex}', 'object': 'response', 'created_at': int(time.time()),
                    'status': 'completed', 'model': request.get('model'), 'output': output,
                    'usage': {'input_tokens': 9000, 'output_tokens': 60, 'total_tokens': 9060,
                              'input_tokens_details': {'cached_tokens': 0}, 'output_tokens_details': {'reasoning_tokens': 0}}}
        self.send_response(200)
        if not request.get('stream'):
            data = json.dumps(response).encode()
            self.send_header('Content-Type', 'application/json')
            self.send_header('Content-Length', str(len(data)))
            self.end_headers()
            self.wfile.write(data)
            return
        self.send_header('Content-Type', 'text/event-stream; charset=utf-8')
        self.send_header('Transfer-Encoding', 'chunked')
        self.end_headers()
        for number, (name, body) in enumerate(events(output, response)):
            data = f'event: {name}\ndata: {json.dumps(body | {"type": name, "sequence_number": number})}\n\n'.encode()
            self.wfile.write(b'%x\r\n%s\r\n' % (len(data), data))
            if name.endswith('text.delta'):
                time.sleep(0.02)
        self.wfile.write(b'0\r\n\r\n')

    def log_message(self, *args):
        pass


def main():
    directory = Path(sys.argv[1])
    certificates(directory)
    server = http.server.ThreadingHTTPServer((sys.argv[2], 443), Handler)
    context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    context.minimum_version = ssl.TLSVersion.TLSv1_2
    context.load_cert_chain(directory / 'cert.pem', directory / 'key.pem')
    server.socket = context.wrap_socket(server.socket, server_side=True)
    print('ready', flush=True)
    server.serve_forever()


if __name__ == '__main__':
    main()
