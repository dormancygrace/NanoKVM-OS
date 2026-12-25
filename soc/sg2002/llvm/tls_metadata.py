"""Describe exactly the OpenSSL source and patches used by the LLVM build."""
import hashlib
import json
from pathlib import Path
import sys

repo, destination = map(Path, sys.argv[1:3])
source = (repo / "platform/sources.lock").read_text().splitlines()
url, digest = next(row.split()[1:] for row in source if row.startswith("openssl "))
patches = [repo / "platform/openssl/hwcrypto.patch", *sorted((repo / "soc/sg2002/crypto/openssl-c906").glob("*.patch"))]
applied = [{"file": path.name, "sha256": hashlib.sha256(path.read_bytes()).hexdigest()}
           for path in patches if "-ml-kem-" not in path.name]
data = {"source": url, "sha256": digest, "patches": applied,
        "configure": sys.argv[3:], "custom_crypto_code": bool(applied),
        "cryptodma": any(p["file"] == "hwcrypto.patch" for p in applied)}
(destination / "source.json").write_text(json.dumps(data, indent=2) + "\n")
profile = {"compiler_family": "clang", "compiler_target": "riscv64-unknown-linux-musl", "lto": "none"}
(destination / "cpu-profile.json").write_text(json.dumps(profile, indent=2) + "\n")
