import { useAtomValue } from 'jotai';

import { computerAtom } from './device';

// Synthetic HDMI frame. Keep the preview and expanded screen identical.
export function Display() {
  const { host, os, cpu, ram, hue } = useAtomValue(computerAtom);
  return (
    <svg
      viewBox="0 0 960 540"
      role="img"
      aria-label={`Simulated console of ${host}`}
      xmlns="http://www.w3.org/2000/svg"
      className="block max-h-full w-full"
    >
      <defs>
        <linearGradient id="sky" x2="0" y2="1">
          <stop stopColor={`hsl(${hue + 35} 78% 21%)`} />
          <stop offset=".7" stopColor={`hsl(${hue} 70% 65%)`} />
          <stop offset="1" stopColor="#fff3bf" />
        </linearGradient>
      </defs>
      <rect width="960" height="540" fill="url(#sky)" />
      <circle cx="734" cy="175" r="72" fill="#fff7d2" />
      <path fill="#143358" opacity=".48" d="M0 184L186 298 470 142 755 330 960 214V540H0Z" />
      <path fill="#112942" d="M0 260L204 385 439 290 600 358 846 216 960 304V540H0Z" />
      <path fill="#071829" d="M0 340L352 484 583 409 743 436 960 321V540H0Z" />
      <rect x="90" y="88" width="537" height="344" rx="13" fill="#07101f" opacity=".94" />
      <g fontFamily="monospace" fontSize="22" fill="#ecf6ff">
        <text x="123" y="147" fill="#67ecc1">
          demo@{host} ~ $ fastfetch
        </text>
        {[os, cpu, `${ram} GiB`, '1920 × 1080'].map((line, i) => (
          <g key={line} transform={`translate(123 ${205 + i * 40})`}>
            <text fill="#88cfff">{['OS', 'CPU', 'Memory', 'Display'][i]}</text>
            <text x="132">{line}</text>
          </g>
        ))}
        <text x="123" y="390" fill="#67ecc1">
          demo@{host} ~ $ ▊
        </text>
      </g>
    </svg>
  );
}
export { Display as Screen };
