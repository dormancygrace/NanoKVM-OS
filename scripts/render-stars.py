"""Render the README milestone bar from GitHub's public stargazer count."""
import sys


def render(stars):
    if stars < 0:
        raise ValueError('Negative star count')
    brew, pve = 225, 1000
    width = 440
    marker = 10 + width * brew / pve
    fill = width * min(stars, pve) / pve
    return f'''<svg xmlns="http://www.w3.org/2000/svg" width="460" height="86" viewBox="0 0 460 86">
  <title>{stars:,} GitHub stars. Homebrew goal {brew}, Community Scripts goal {pve:,}.</title>
  <g font-family="DejaVu Sans, sans-serif" font-size="15" font-weight="bold">
    <text x="10" y="20" fill="#148566">★ {stars:,} GitHub stars</text>
    <rect x="10" y="33" width="{width}" height="10" rx="5" fill="#808994" fill-opacity=".32"/>
    <rect x="10" y="33" width="{fill:g}" height="10" rx="5" fill="#20b884"/>
    <path d="M{marker:g} 30v19 M450 30v19" stroke="#868e99" stroke-width="3" stroke-linecap="round"/>
    <text x="{marker:g}" y="72" text-anchor="middle" fill="#808994">Homebrew · {brew}</text>
    <text x="450" y="72" text-anchor="end" fill="#808994">Community Scripts · {pve:,}</text>
  </g>
</svg>'''


if __name__ == '__main__':
    print(render(int(sys.argv[1])))
