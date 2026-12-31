#!/usr/bin/env python3
"""Build an optional RustDesk APK and its complete corresponding source.
The daemon is optimized with the execution profile recorded on a NanoKVM
(addons/rustdesk/pgo); --pgo generate builds only the instrumented daemon that
records one.
No device access, package installation, signing, publication or image changes.
"""
import argparse
import hashlib
import json
import lzma
import re
import shlex
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tarfile
import tempfile

import addon_llvm
import atexit
import tomllib

sys.path.insert(0,str(Path(__file__).resolve().parent))
import rust_profile_rename  # noqa: E402

parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument("--apk",type=Path,help="host apk-tools 3 with mkpkg; not needed with --pgo generate")
parser.add_argument("--output",type=Path,required=True)
parser.add_argument("--package-revision", type=int, help="package revision for this fresh source/build; defaults to the recipe for the same version, otherwise zero")
parser.add_argument("--pgo",choices=("use","generate"),default="use",help="use: optimize with the recorded execution profile (the package); generate: only build the instrumented daemon that records one, and its load rdload (addons/rustdesk/pgo/README.md)")
parser.add_argument("--pgo-profile",type=Path,help="with --pgo use: another recording (.proftext.xz) than the committed one, a candidate to measure (pgo/README.md)")
source_group=parser.add_mutually_exclusive_group(required=True)
source_group.add_argument("--source-url",help="public URL of the Git tree this package revision is built from")
source_group.add_argument("--local-only",action="store_true",help="local unpublished package with corresponding source beside the APK")
args=parser.parse_args()
if args.pgo!="generate" and not args.apk:
    parser.error("--apk is needed to make the package")
root=Path(__file__).resolve().parents[1]
source=root/"addons/rustdesk"
version=tomllib.loads((source/"Cargo.toml").read_text())["package"]["version"]
pkg=root/"firmware/alpine/packages/nanokvm-rustdesk"
recipe=(pkg/"APKBUILD").read_text()
pkgver=re.search(r"^pkgver=(\S+)$",recipe,re.M).group(1)
revision=re.search(r"^pkgrel=([0-9]+)$",recipe,re.M).group(1)
# The checked-in recipe is a packaging template. Each build writes its own
# version, source URL and checksum into the APKBUILD published with the add-on.
if pkgver != version:
    revision="0"
if args.package_revision is not None:
    if args.package_revision < 0:
        parser.error("--package-revision must be nonnegative")
    revision=str(args.package_revision)
recipe=re.sub(r"^pkgver=\S+$", lambda _: "pkgver="+version, recipe, flags=re.M)
recipe=re.sub(r"^pkgrel=[0-9]+$", "pkgrel="+revision, recipe, flags=re.M)
package_version=f"{version}-r{revision}"
if args.source_url and not args.source_url.startswith("https://"):
    raise SystemExit("--source-url must be an HTTPS URL")
build=root/"work/rustdesk-dist"
build.mkdir(parents=True, exist_ok=True)
output=args.output.resolve()
output.mkdir(parents=True,exist_ok=True)
# A fresh root isolates both source and payload from every earlier build.
# TemporaryDirectory removes only this newly-created host directory at exit.
staging=tempfile.TemporaryDirectory(prefix=f"build-{package_version}-",dir=build)
atexit.register(staging.cleanup)
staging_root=Path(staging.name)
stage=staging_root/f"nanokvm-rustdesk-{version}"
stage.mkdir()
for expected in [f"nanokvm-rustdesk-{version}-source.tar.gz",f"nanokvm-rustdesk-{package_version}.apk","APKBUILD"]:
    if (output/expected).exists():
        raise SystemExit(f"refusing to overwrite artifact: {output/expected}")
for name in ["src","tests","pgo","Cargo.toml","Cargo.lock","LICENSE","NOTICE","README.md","upstream.json","rust-toolchain.toml"]:
    p=source/name
    if p.is_dir():shutil.copytree(p,stage/name,dirs_exist_ok=True,ignore=shutil.ignore_patterns("target"))
    elif p.exists():shutil.copyfile(p,stage/name)
with (build/"cargo-vendor.log").open("w") as vendor_log:
    vendor=subprocess.check_output(["cargo","vendor","--locked","--offline","--versioned-dirs",str(stage/"vendor")],cwd=source,text=True,stderr=vendor_log)
# The source's .cargo/config.toml carries the C906 code generation flags;
# append the vendored-source settings (cargo vendor prints an absolute path,
# made relative so the archive is relocatable).
cargo_config=(source/".cargo/config.toml").read_text()
(stage/".cargo").mkdir(exist_ok=True)
(stage/".cargo/config.toml").write_text(cargo_config.rstrip()+"\n\n"+vendor.replace(str(stage/"vendor"),"vendor"))
tomllib.loads((stage/".cargo/config.toml").read_text())
target="riscv64gc-unknown-linux-musl"
target_dir=root/"work"/"rust-target"
rust_flags=tomllib.loads(cargo_config)["target"][target]["rustflags"]
# .cargo/config.toml links the linker's musl (1.2.6), not rustup's older
# self-contained copy (link-self-contained=no). Of the self-contained files
# only LLVM's libunwind.a is still needed; it does not depend on the C library.
# It goes into a directory of its own, so rustup's libc.a stays out of the
# search path.
rust_sysroot=Path(subprocess.check_output(["rustc","--print","sysroot"],cwd=source,text=True).strip())
unwind_dir=root/"work"/"rust-unwind"
unwind_dir.mkdir(parents=True,exist_ok=True)
shutil.copyfile(rust_sysroot/"lib/rustlib"/target/"lib/self-contained/libunwind.a",unwind_dir/"libunwind.a")
build_flags=rust_flags+["-C",f"link-arg=-L{unwind_dir}"]
# Profile-guided optimization: the code the recorded sessions ran is laid out
# and optimized for speed, the rest for size (pgo/README.md). The profile names
# functions by their mangled symbols, which carry the hash of each crate's
# version and of all its dependencies: a new version of one crate renames the
# functions of every crate above it, and a profile of another compiler or
# Cargo profile gives no counts at all, without an error. LLVM reports each
# function it finds no counts for, and each whose counts it discards because
# its control flow changed. When functions lack counts, the records of the
# same functions under their old names are renamed (scripts/rust_profile_rename.py)
# and the daemon is built again with them; what then still lacks counts, more
# than a tenth of the profile, fails the build.
# Cargo runs rustc for registry crates with --cap-lints allow, which silences
# every warning of theirs, LLVM's too: a wrapper caps their lints at warn.
pgo_text=args.pgo_profile.resolve() if args.pgo_profile else source/"pgo/nanokvm-rustdesk.proftext.xz"
pgo_record=None
load_flags=" ".join(build_flags)
if args.pgo=="generate":
    build_flags+=["-C","profile-generate=/var/tmp/nanokvm-rustdesk-pgo"]
    target_dir=root/"work"/"rust-target-pgo-generate"
else:
    host=re.search(r"^host: (\S+)$",subprocess.check_output(["rustc","-vV"],cwd=source,text=True),re.M).group(1)
    llvm_bin=rust_sysroot/"lib/rustlib"/host/"bin"
    profdata=llvm_bin/"llvm-profdata"
    if not profdata.exists():
        raise SystemExit(f"{profdata} is missing: rustup installs it with rust-toolchain.toml's llvm-tools component")
    if not rust_profile_rename.available():
        raise SystemExit("c++filt (GNU binutils) is missing: it demangles the profile's Rust symbols")
    pgo_dir=staging_root/"pgo"
    pgo_dir.mkdir()
    with lzma.open(pgo_text,"rt") as packed:
        text=packed.read()
    # The profile the daemon is built with; after a renaming, the renamed one. It is
    # the source archive's pgo/nanokvm-rustdesk.proftext.xz (input: what it came from).
    used_profile=pgo_text.read_bytes()
    pgo_record={"profile":"pgo/nanokvm-rustdesk.proftext.xz","sha256":hashlib.sha256(used_profile).hexdigest(),
                "input":{"profile":str(args.pgo_profile) if args.pgo_profile else "pgo/nanokvm-rustdesk.proftext.xz","sha256":hashlib.sha256(used_profile).hexdigest()},
                "functions":text.count("\n# Func Hash:\n")}
    wrapper=staging_root/"rustc-cap-lints-warn"
    wrapper.write_text("""#!/bin/sh
# cargo's --cap-lints allow silences LLVM's profile warnings: warn instead
prev=
for a; do
    shift
    [ "$prev" = --cap-lints ] && [ "$a" = allow ] && a=warn
    set -- "$@" "$a"
    prev=$a
done
exec "$@"
""")
    wrapper.chmod(0o755)
# No RUSTFLAGS: it would override the flags of .cargo/config.toml. The
# target-specific variable replaces them too, so it repeats them in full.
env={k:v for k,v in os.environ.items() if k not in ("RUSTFLAGS","CARGO_ENCODED_RUSTFLAGS")}
# The linker: Clang with LLD and the musl of the LLVM build (scripts/addon_llvm.py; LLVM_ROOT, C906_ROOT,
# NANOKVM_LLVM_SDK in the environment).
toolchain=addon_llvm.tools(root/"work"/"rustdesk-llvm")
env.update(CARGO_TARGET_DIR=str(target_dir),CARGO_TARGET_RISCV64GC_UNKNOWN_LINUX_MUSL_LINKER=str(toolchain.cc))
# No colors: the log is parsed (CARGO_TERM_COLOR may say always).
cargo_command=["cargo","build","--color","never","--locked","--release","--target",target]
cargo_log=build/"cargo-build.log"

def cargo_build(flags,log_path):
    env["CARGO_TARGET_RISCV64GC_UNKNOWN_LINUX_MUSL_RUSTFLAGS"]=" ".join(flags)
    with log_path.open("w") as log:
        built=subprocess.run(cargo_command,cwd=source,env=env,stdout=log,stderr=subprocess.STDOUT)
    if built.returncode!=0:
        print(log_path.read_text()[-20000:])
        raise SystemExit(f"cargo build failed; log: {log_path}")
    return log_path.read_text()

def cargo_build_with_profile(profile_text,name,log_path):
    (pgo_dir/f"{name}.proftext").write_text(profile_text)
    subprocess.run([str(profdata),"merge","-o",str(pgo_dir/f"{name}.profdata"),str(pgo_dir/f"{name}.proftext")],check=True)
    return cargo_build(build_flags+["-C",f"profile-use={pgo_dir/(name+'.profdata')}","-C","llvm-args=-pgo-warn-missing-function"],log_path)

def built_rlibs():
    """The rlibs of the build just made (Cargo lists them again without building), and the standard library's."""
    listed=subprocess.run(cargo_command+["--message-format=json"],cwd=source,env=env,capture_output=True,text=True,check=True).stdout
    rlibs=[f for line in listed.splitlines() if line.startswith("{")
           for f in json.loads(line).get("filenames") or [] if f.endswith(".rlib")]
    return rlibs+[str(f) for f in (rust_sysroot/"lib/rustlib"/target/"lib").glob("*.rlib")]

if args.pgo=="generate":
    cargo_build(build_flags,cargo_log)
else:
    env["RUSTC_WRAPPER"]=str(wrapper)
    log_text=cargo_build_with_profile(text,"nanokvm-rustdesk",cargo_log)
    missing=rust_profile_rename.missing_functions(log_text)
    pgo_record["functions_without_counts_before_renaming"]=len(missing)
    if missing:
        renamed_text,stats=rust_profile_rename.rename(text,missing,rust_profile_rename.build_ids(built_rlibs(),llvm_bin))
        pgo_record["records_renamed"]=stats["renamed"]
        pgo_record["call_targets_renamed"]=stats["call_targets_renamed"]
        print(f"execution profile: {len(missing)} functions of this build without counts; {stats['renamed']} records renamed for them "
              f"({stats['call_targets_renamed']} indirect-call targets), {stats['ambiguous']} left out with more than one match")
        if stats["renamed"]:
            renamed=build/"nanokvm-rustdesk.renamed.proftext.xz"
            used_profile=lzma.compress(renamed_text.encode(),preset=9)
            renamed.write_bytes(used_profile)
            pgo_record["sha256"]=hashlib.sha256(used_profile).hexdigest()
            print(f"renamed profile: {renamed} (commit it as pgo/nanokvm-rustdesk.proftext.xz to build once)")
            shutil.copyfile(cargo_log,build/"cargo-build-before-renaming.log")
            log_text=cargo_build_with_profile(renamed_text,"nanokvm-rustdesk-renamed",cargo_log)
    (stage/"pgo/nanokvm-rustdesk.proftext.xz").write_bytes(used_profile)
binary=target_dir/target/"release"/"nanokvm-rustdesk"
if args.pgo=="generate":
    instrumented=output/"nanokvm-rustdesk-pgo-generate"
    shutil.copyfile(binary,instrumented)
    instrumented.chmod(0o755)
    # The load runs beside it: built for the same system, without counters.
    env["CARGO_TARGET_RISCV64GC_UNKNOWN_LINUX_MUSL_RUSTFLAGS"]=load_flags
    subprocess.run(cargo_command,cwd=root/"addons/rustdesk/pgo/load",env=env,check=True)
    shutil.copy(target_dir/target/"release"/"rdload",output/"rdload")
    print(instrumented)
    raise SystemExit(0)
pgo_record["functions_without_counts"]=log_text.count("no profile data available for function")
pgo_record["functions_changed"]=log_text.count("function control flow change detected")
print(f"execution profile: {pgo_record['functions']} functions, {pgo_record['functions_without_counts']} of this build without counts, {pgo_record['functions_changed']} changed since the recording")
# A function whose control flow changed since the recording loses its counters too.
if pgo_record["functions_without_counts"]+pgo_record["functions_changed"]>pgo_record["functions"]//10:
    raise SystemExit(f"{pgo_text} does not fit this build (compiler, crates or profile changed): record it again (pgo/README.md); log: {cargo_log}")
# musl 1.2.6 rounds the new thread's stack down to 16 bytes before __clone stores
# fn and arg: c.andi a1,-16 (c1 99) before c.addi a1,-16 (c1 15) and the stores
# c.sd a0,0(a1); c.sd a3,8(a1) (88 e1 94 e5). Refuse a binary without it.
image=binary.read_bytes()
clone_sites=[m.start() for m in re.finditer(re.escape(bytes.fromhex("c11588e194e5")),image)]
if not clone_sites or any(image[i-2:i]!=bytes.fromhex("c199") for i in clone_sites):
    raise SystemExit(f"{binary}: __clone does not align the thread stack (musl older than 1.2.6 linked)")
build_profile={
    "profile":"release",
    "target":target,
    "rustflags":rust_flags,
    "libc":"the linker's musl (link-self-contained=no); __clone stack alignment checked",
    "linker":subprocess.check_output([str(toolchain.cc),"--version"],text=True).splitlines()[0]+", LLD",
    "cargo_profile":tomllib.loads((source/"Cargo.toml").read_text()).get("profile",{}).get("release",{}),
    "execution_profile":pgo_record,
    "rustc":subprocess.check_output(["rustc","-vV"],cwd=source,text=True),
    "binary_sha256":hashlib.sha256(binary.read_bytes()).hexdigest(),
    "scope":"T-Head scalar extensions; no RVV 0.7.1 code generation in this Rust backend"
}
(stage/"build-profile.json").write_text(json.dumps(build_profile,indent=2)+"\n")
# Recipes and build inputs travel in the published source, not in the APK.
shutil.copytree(pkg,stage/"packaging")
# A corresponding-source tar cannot embed its own digest. Preserve the build
# recipe as a template; the production recipe beside the archive is checksummed.
embedded_recipe=stage/"packaging/APKBUILD"
embedded_recipe.write_text(recipe)
embedded_recipe.rename(stage/"packaging/APKBUILD.in")
shutil.copyfile(Path(__file__),stage/"packaging/build-rustdesk-addon.py")
shutil.copyfile(Path(rust_profile_rename.__file__),stage/"packaging/rust_profile_rename.py")
(stage/"packaging/BUILD.md").write_text("""# Packaging this source

The source root builds and tests with cargo --locked --offline using the
vendored crates. See the source README for the exact static RISC-V target.
For a native riscv64 Alpine build, use the checksummed APKBUILD distributed
beside this immutable source archive, and copy nanokvm-rustdesk* from this
directory into its recipe directory. APKBUILD.in here records the recipe shape,
not a production download checksum (an archive cannot contain its own digest). The standalone builder here is
preserved as a record of the NanoKVM firmware repository's packaging script;
it expects that repository's addons/rustdesk and firmware/alpine layout.
pgo/nanokvm-rustdesk.proftext.xz is the execution profile the binary was built
with; after a crate update the builder renames its records first
(rust_profile_rename.py here), and build-profile.json names both profiles.
The APK contains binary, lifecycle hooks, license, upstream metadata and a
source URL record. It does not contain this archive or vendored crates.
""")
archive=output/f"nanokvm-rustdesk-{version}-source.tar.gz"
with tarfile.open(archive,"w:gz") as tar:tar.add(stage,arcname=stage.name)
# The recipe for a native Alpine build: it takes the archive from beside it.
checksum_block="sha512sums=\""+hashlib.sha512(archive.read_bytes()).hexdigest()+"  "+archive.name+"\n"+"\n".join(hashlib.sha512((pkg/name).read_bytes()).hexdigest()+"  "+name for name in ["nanokvm-rustdesk.initd","nanokvm-rustdesk-c906.toml"])+"\"\n"
production_recipe_input=re.sub(
    r"(?m)^sourceurl=.*$",
    lambda _: "sourceurl="+shlex.quote(archive.name),
    recipe,
)
production_recipe=re.sub(r"(?ms)^sha512sums=.*\Z", "",production_recipe_input).rstrip()+"\n\n"+checksum_block
(output/"APKBUILD").write_text(production_recipe)
payload=staging_root/"payload"
def install(src,dest,mode=0o644):
    path=payload/dest.lstrip("/")
    path.parent.mkdir(parents=True,exist_ok=True)
    shutil.copyfile(src,path)
    path.chmod(mode)
install(binary,"usr/bin/nanokvm-rustdesk",0o755)
install(pkg/"nanokvm-rustdesk.initd","etc/init.d/nanokvm-rustdesk",0o755)
install(source/"LICENSE","usr/share/licenses/nanokvm-rustdesk/LICENSE")
install(source/"NOTICE","usr/share/licenses/nanokvm-rustdesk/NOTICE")
source_record=staging_root/"source.json"
# A published build links the Git tree of its tag; its archive is not published.
record={"url":args.source_url,"publication":"git-tree","package_version":package_version,"build_profile":"release"}
if args.local_only:
    record.update(archive=archive.name,publication="local-unpublished",sha256=hashlib.sha256(archive.read_bytes()).hexdigest())
source_record.write_text(json.dumps(record,indent=2)+"\n")
install(source_record,"usr/share/nanokvm-rustdesk/source.json")
install(source/"upstream.json","usr/share/nanokvm-rustdesk/upstream.json")
install(stage/"build-profile.json","usr/share/nanokvm-rustdesk/build-profile.json")
apkfile=output/f"nanokvm-rustdesk-{package_version}.apk"
command=[str(args.apk.resolve()),"mkpkg","--files",str(payload),"--output",str(apkfile)]
for value in ["name:nanokvm-rustdesk",f"version:{package_version}","arch:riscv64","license:AGPL-3.0-only","description:RustDesk HDMI and USB HID endpoint for NanoKVM OS","depends:nanokvm-os>=4.2.0 nanokvm-rustdesk-bridge=2 nanokvm-rustdesk-webrtc=1 nanokvm-rustdesk-audio=1 nanokvm-rustdesk-auto-codec=1 nanokvm-rustdesk-usb-defaults=1 openrc","url:https://github.com/dormancygrace/NanoKVM-OS/tree/main/addons/rustdesk"]:
    command+=["--info",value]
for action in ["pre-upgrade","post-upgrade","pre-deinstall"]:
    command+=["--script",action+":"+str(pkg/("nanokvm-rustdesk."+action))]
# mkpkg preserves filesystem ownership. Never ship a developer's UID.
# Run under fakeroot, or assemble the already-built payload as root.
for path in [payload, *payload.rglob("*")]:
    stat = path.stat()
    if stat.st_uid != 0 or stat.st_gid != 0:
        try:
            os.chown(path, 0, 0)
        except PermissionError:
            raise SystemExit("Payload is ready. Run this script with fakeroot for root:root APK ownership.")
subprocess.run(command,check=True)
print(apkfile)
print(archive)
