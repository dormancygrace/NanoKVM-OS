"""Check actual build output, including jobs with their own redirected logs."""

from pathlib import Path
import re
import sys

# Configuration probes deliberately try invalid programs. Only consume build
# logs, never config.log, CMake scratch directories or upstream test fixtures.
EXTRA = {
    "bootloaders": ("fip/fiptool.log",),
    "modules": ("modules/*.log",),
    "exfat": ("tools/exfatprogs-*.log",),
    "tpu": ("tpu/build/*.log",),
    "server-libs": ("server/out/deps/*.log",),
    "server": ("server/out/*.log",),
}
# pnpm reports a completed transfer or answer that was slow. Keep the
# notice in the stage log. Failed requests and package warnings still fail.
SLOW_REGISTRY = re.compile(
    r"\[WARN\] (?:Tarball download average speed [\d.]+ [KMGT]?i?B/s "
    r"\(size [\d.]+ [KMGT]?i?B\) is below [\d.]+ [KMGT]?i?B/s: https?://\S+ \(GET\)"
    r"|Request took \d+ms: https?://\S+)"
)
DIAGNOSTIC = re.compile(
    r"\bError \d+ \(ignored\)|\b\w+Warning:|"
    r"\b(?:fatal(?: error)?|error):|\bwarning(?:\s+\([\w-]+\))?\s*:|^\s*(?-i:WARNING|WARN)\b"
    r"|\bcmake (?:deprecation )?warning\b|\[warn(?:ing)?\]|\[-W[\w-]+\]"
    r"|\bnot a recognized (?:feature|processor)\b|\b\d+ warnings? generated\.",
    re.IGNORECASE,
)
COLOR = re.compile(r"\x1b\[[0-9;]*m")


def check(root, steps):
    if not steps:
        raise SystemExit("Expected at least one build stage")
    logs = {root / (step + ".log") for step in steps}
    for step in steps:
        for pattern in EXTRA.get(step, ()):
            extra = list((root / "boardbuild").glob(pattern))
            if not extra:
                raise SystemExit(f"Missing {step} build logs matching {pattern}")
            logs.update(extra)
    count = 0
    for path in sorted(logs):
        with path.open(errors="replace") as log:
            for line_no, line in enumerate(log, 1):
                message = COLOR.sub("", line).strip()
                if path == root / "web.build.log" and SLOW_REGISTRY.fullmatch(message):
                    continue
                if DIAGNOSTIC.search(message):
                    print(f"{path.relative_to(root)}:{line_no}: {line.rstrip()}", file=sys.stderr)
                    count += 1
    if count:
        raise SystemExit(f"Found {count} diagnostic lines across {len(logs)} logs")
    print(f"Checked {len(logs)} build logs for warnings and errors")


if __name__ == "__main__":
    check(Path(sys.argv[1]), sys.argv[2:])
