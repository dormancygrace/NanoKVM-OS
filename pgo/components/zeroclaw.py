# SPDX-License-Identifier: GPL-3.0-only
"""The ZeroClaw add-on: LLVM counters (firmware/alpine/packages/nanokvm-zeroclaw, pgo/README.md).

The instrumented program (scripts/build-zeroclaw-addon.py --pgo generate: zeroclaw-pgo-generate in --build) is
bind-mounted over /usr/bin/zeroclaw. The server starts it for each agent chat (zeroclaw acp) and it writes its
counters when the chat closes. Needs ZeroClaw configured on the device with a provider and its key (--with agent).
"""

from components import Scenario

NAME = 'zeroclaw'
KIND = 'llvm'
MANIFEST = 'firmware/alpine/packages/nanokvm-zeroclaw/manifest.json'
PROFILE = 'zeroclaw.proftext.xz'
COUNTERS = '/var/tmp/nanokvm-zeroclaw-pgo'
SERVICE = 'nanokvm-app'
# The server too when the build directory has one (a device whose installed server is older than the agent).
PROGRAMS = {'/usr/bin/zeroclaw': ('zeroclaw-pgo-generate', 'zeroclaw'),
            '/kvmapp/server/NanoKVM-Server': ('NanoKVM-Server', None)}
PROCESSES = ['NanoKVM-Server', 'zeroclaw']
MEASURED = ['zeroclaw']
STATE = ['/etc/nkos/ai-control.mode']


def chat(prompts, cancel=None):
    def run(c):
        c.bridge.run('api', method='PUT', path='/api/ai/control/mode', body={'mode': 'agent'})
        r = c.bridge.run('agent', secs=420, prompts=prompts, cancel=cancel)
        if r.get('timeout') or (r.get('error') and not cancel):
            raise RuntimeError(f'agent: {r}')
        c.last_session = r['session']
        return {'runs': r['runs'], 'tools': r['tools']}
    return run


def resume(c):
    session = getattr(c, 'last_session', None)
    if not session:
        raise RuntimeError('resume runs after a chat scenario')
    r = c.bridge.run('agent', secs=240, session=session, prompts=['And what changed since your last answer?'])
    return {'runs': r['runs']}


SCENARIOS = [
    Scenario('vision', 50, {'agent'}, chat([
        'Take a screenshot and describe what is on the screen in two sentences.',
        'Is there any text on the screen? Quote the first line.',
        'Take another screenshot and tell me what differs from the first one.']),
        'a screenshot and its description, a question about it, a second screenshot compared'),
    Scenario('text', 25, {'agent'}, chat(['Say hello in five words.', 'Now in French.']), 'two short text turns'),
    Scenario('resume', 15, {'agent'}, resume, 'the last chat loaded again in a new process, one more turn'),
    Scenario('cancel', 10, {'agent'}, chat(['Take a screenshot and describe it in detail.'], cancel=2),
             'a screenshot turn cancelled after 2 s'),
]
