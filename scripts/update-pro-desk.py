"""Refresh the public Pro Desk total without recording individual sponsorships."""
from datetime import datetime
from decimal import Decimal
import json
from pathlib import Path
import re
import subprocess

# First public README with the fundraiser (d68ae440). GitHub's since is inclusive.
START = '2026-12-15T13:10:51Z'
GOAL = 20000  # USD cents
QUERY = """
query($since: DateTime!, $after: String) {
  viewer {
    login
    sponsorsActivities(first: 100, after: $after, since: $since,
                       actions: [NEW_SPONSORSHIP], includePrivate: true, includeAsSponsor: false) {
      totalCount
      pageInfo { hasNextPage endCursor }
      nodes { id timestamp sponsorsTier { isOneTime monthlyPriceInCents } }
    }
  }
}
"""


def page(cursor):
    args = ['gh', 'api', 'graphql', '-f', 'query=' + QUERY, '-f', 'since=' + START]
    if cursor:
        args.extend(['-f', 'after=' + cursor])
    result = subprocess.run(args, capture_output=True, check=False)
    if result.returncode:
        raise RuntimeError('GitHub Sponsors query failed. Check SPONSORS_READ_TOKEN and read:user access.')
    response = json.loads(result.stdout)
    if response.get('errors'):
        raise RuntimeError('Incomplete GitHub Sponsors response')
    viewer = response['data']['viewer']
    if viewer['login'] != 'dormancygrace':
        raise RuntimeError('Expected the fundraiser owner as the GitHub Sponsors viewer')
    return viewer['sponsorsActivities']


def total():
    start = datetime.fromisoformat(START)
    cents = 0
    seen = set()
    cursor = None
    cursors = set()
    while True:
        data = page(cursor)
        for event in data['nodes']:
            if not event or not event.get('sponsorsTier'):
                raise RuntimeError('GitHub withheld sponsorship details. Check read:user access.')
            if event['id'] in seen:
                raise RuntimeError('Sponsorship history changed during pagination. Retry the update.')
            seen.add(event['id'])
            tier = event['sponsorsTier']
            if not tier['isOneTime'] or datetime.fromisoformat(event['timestamp']) < start:
                continue
            amount = tier['monthlyPriceInCents']
            if type(amount) is not int or amount <= 0:
                raise ValueError('Invalid sponsorship amount')
            cents += amount
        info = data['pageInfo']
        if not info['hasNextPage']:
            if len(seen) != data['totalCount']:
                raise RuntimeError('Incomplete sponsorship history')
            return cents
        if not info['endCursor'] or info['endCursor'] in cursors:
            raise RuntimeError('Invalid sponsorship cursor')
        cursor = info['endCursor']
        cursors.add(cursor)


def dollars(cents):
    return str(cents // 100) if cents % 100 == 0 else f'{cents // 100}.{cents % 100:02}'


def update(cents):
    readme = Path('README.md')
    bar = Path('.github/assets/pro-desk.svg')
    text = readme.read_text()
    svg = bar.read_text()
    label = '**NanoKVM Pro Desk · Wi-Fi + PoE** — $'
    pattern = '^' + re.escape(label) + r'([0-9]+(?:\.[0-9]{2})?) of \$' + dollars(GOAL) + '$'
    matches = re.findall(pattern, text, re.MULTILINE)
    if len(matches) != 1:
        raise ValueError('Expected one Pro Desk goal in README.md')
    # New sponsorships are cumulative. Never erase a published amount on an incomplete read.
    if cents < Decimal(matches[0]) * 100:
        raise ValueError('Reported total decreased. Check Sponsors access and the campaign start date.')
    text = re.sub(pattern, label + dollars(cents) + ' of $' + dollars(GOAL), text, flags=re.MULTILINE)
    svg, count = re.subn(r'(<rect id="funded" width=")[0-9.]+(")', lambda m: m[1] + dollars(min(cents, GOAL)) + m[2], svg)
    if count != 1:
        raise ValueError('Expected one Pro Desk progress bar')
    readme.write_text(text)
    bar.write_text(svg)


if __name__ == '__main__':
    update(total())
