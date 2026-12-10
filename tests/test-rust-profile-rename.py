#!/usr/bin/env python3
"""scripts/rust_profile_rename.py on symbols of the RustDesk daemon (serde_json 1.0.154 -> 1.0.157).

Needs GNU c++filt (binutils).
"""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "scripts"))
import rust_profile_rename as r  # noqa: E402


def record(name, flow, counts):
    return f"{name}\n# Func Hash:\n{flow}\n# Num Counters:\n{len(counts)}\n# Counter Values:\n" + "\n".join(map(str, counts))


OLD_LOCAL = "serde_json.91af5129d127a04a-cgu.0;_RNvNtCscvtzmWS9j4I_10serde_json5value11parse_index"
NEW_UNIT, NEW_LOCAL = "serde_json.db28eb46d4688c45-cgu.0", "_RNvNtCsiOA7Qn5ZK6f_10serde_json5value11parse_index"
OLD_MAIN, NEW_MAIN = "_RNvCsa0ZC0yJYBXv_16nanokvm_rustdesk4main", "_RNvCs5GZBMLGYB5O_16nanokvm_rustdesk4main"
# Two versions of curve25519-dalek with the same function: 4.1.3 (LTaHCAmyzo) is unchanged,
# 5.1.0 (2CuMeq33GJJ) now has the hash e2uHNzmIE1T.
CURVE = "_RNvMNtCs{}_16curve25519_dalek6scalarNtB2_6Scalar20from_bytes_mod_order"
# A core function's local copy in the daemon: the same symbol, a new codegen unit.
KIND = "_RNvMNtNtCseq9rG7H8hae_4core2io5errorNtB2_5Error4kind"
OLD_UNIT, LIVE_UNIT = "nanokvm_rustdesk.0b9f1c39a2a5d1e4-cgu.0", "nanokvm_rustdesk.4250aa2502605e5e-cgu.0"
# A caller whose own name stays: its indirect-call targets are renamed.
CALLER = "_RNvCs5GZBMLGYB5O_16nanokvm_rustdesk6caller"
# A function whose control flow changed keeps no counters.
OLD_CHANGED, NEW_CHANGED = "_RNvCsa0ZC0yJYBXv_16nanokvm_rustdesk3run", "_RNvCs5GZBMLGYB5O_16nanokvm_rustdesk3run"

CALLS = ("\n# Num Value Kinds:\n1\n# ValueKind = IPVK_IndirectCallTarget:\n0\n# NumValueSites:\n1\n2\n"
         f"{OLD_LOCAL}:5\n{OLD_CHANGED}:2")
text = "# IR level Instrumentation Flag\n:ir\n" + "\n\n".join([
    record(OLD_LOCAL, 1029578616327214664, [7, 0]),
    record(f"{OLD_UNIT};{KIND}", 33, [19254]),
    record(CALLER, 12, [1]) + CALLS,
    record(OLD_MAIN, 675568560332492537, [1]),
    record(CURVE.format("2CuMeq33GJJ"), 11, [5]),
    record(CURVE.format("LTaHCAmyzo"), 11, [9]),
    record(OLD_CHANGED, 22, [3]),
]) + "\n"
missing = [
    (NEW_UNIT, NEW_LOCAL, "1029578616327214664"),
    ("nanokvm_rustdesk.4250aa2502605e5e-cgu.0", NEW_MAIN, "675568560332492537"),
    ("curve25519_dalek.0123456789abcdef-cgu.0", CURVE.format("e2uHNzmIE1T"), "11"),
    ("nanokvm_rustdesk.4250aa2502605e5e-cgu.0", NEW_CHANGED, "23"),
    (LIVE_UNIT, KIND, "33"),
]
live = ({("curve25519_dalek", "sLTaHCAmyzo_"), ("curve25519_dalek", "se2uHNzmIE1T_"), ("nanokvm_rustdesk", "s5GZBMLGYB5O_"),
         ("serde_json", "siOA7Qn5ZK6f_"), ("core", "seq9rG7H8hae_")}, {NEW_UNIT, LIVE_UNIT})

assert r.missing_functions(
    f"warning: {NEW_UNIT}: no profile data available for function {NEW_LOCAL} Hash = 1029578616327214664 up to 0 count discarded\n"
) == [missing[0]]
new, stats = r.rename(text, missing, live)
names = [line for line in new.split("\n") if line.startswith(("_R", "serde_json.", "nanokvm_rustdesk."))]
assert names == [f"{NEW_UNIT};{NEW_LOCAL}", f"{LIVE_UNIT};{KIND}", CALLER,
                 f"{NEW_UNIT};{NEW_LOCAL}:5", f"{OLD_CHANGED}:2",
                 NEW_MAIN, CURVE.format("e2uHNzmIE1T"), CURVE.format("LTaHCAmyzo"), OLD_CHANGED], names
assert stats == {"renamed": 4, "ambiguous": 0, "call_targets_renamed": 1}, stats
assert new.startswith("# IR level Instrumentation Flag\n:ir\n") and new.endswith("\n")
# Without knowing which crates are live, the two curve25519-dalek records stay apart.
_, stats = r.rename(text, missing, None)
assert stats["renamed"] == 3 and stats["ambiguous"] == 1, stats
# A local record whose codegen unit is in the build keeps its name.
_, stats = r.rename(text, missing, (live[0], live[1] | {OLD_UNIT}))
assert stats["renamed"] == 3, stats
# Renaming back gives the profile it started from.
back, _ = r.rename(new, [(OLD_LOCAL.split(";")[0], OLD_LOCAL.split(";")[1], "1029578616327214664"),
                         ("nanokvm_rustdesk.0-cgu.0", OLD_MAIN, "675568560332492537"),
                         ("curve25519_dalek.0-cgu.0", CURVE.format("2CuMeq33GJJ"), "11"),
                         (OLD_UNIT, KIND, "33")],
                   ({("curve25519_dalek", "sLTaHCAmyzo_"), ("curve25519_dalek", "s2CuMeq33GJJ_"), ("core", "seq9rG7H8hae_")},
                    {OLD_LOCAL.split(";")[0], OLD_UNIT}))
assert back == text, back
print("rust_profile_rename: ok")
