# Dependency maintenance

Dependency automation follows the C++ firmware on `main`. The historical Go
server on `v4` is frozen. Automatic CI excludes pull requests targeting `v4`.
Production release tags and manual releases have separate triggers.

NanoKVM OS uses two complementary update checks: Dependabot creates dependency PRs, and **Upstream dependency watch** checks current pins, available versions and errors in its Actions log and job summary. Separate jobs propose eligible Linux updates and the configured native/platform dependencies as draft PRs. Neither job creates or updates issues. Standard GitHub-hosted runners suffice for this public repository. Neither service deploys to devices or automatically merges changes.

## Dependabot

`.github/dependabot.yml` checks these manifests daily at 06:00 UTC:

- All repository GitHub Actions.
- `web/package.json` and `web/pnpm-lock.yaml`, including direct development dependencies, and the documentation site (`docs-site/`, VitePress). Security alerts also cover transitive packages.
- RustDesk and its PGO load generator (both Cargo manifests and lockfiles), plus the pinned Rust toolchain.
- The Windows host sensor agent's NuGet references, including LibreHardwareMonitorLib and the .NET Framework reference assemblies.
- The Python requirements for TPU conversion and training. Both use the same TPU-MLIR and NumPy constraints. Dependabot updates the PyYAML version pinned in `soc/sg2002/tpu/models/requirements.txt`. The independent watcher reports the newest NumPy within the shared ABI constraint. TPU-MLIR releases go through calibration review.

Minor/patch updates are grouped; major npm/Cargo upgrades remain separate candidates. Security updates have separate groups and are enabled in repository settings. The explicit **three-day cooldown** delays normal update PRs, not the check's visibility of new releases. Daily checks avoid adding a full week after that waiting period. Open-PR limits limit queued PRs, not inventory coverage.

Intentional exceptions have separate monitoring:

| Dependabot exception | Independent check / reason |
|---|---|
| Major `@types/node` bumps | The watcher reports latest; types stay aligned with the selected Node 26 runtime until a deliberate migration. |

The frontend and script CI suites remain mandatory. RustDesk has a host `cargo test --locked` job so Cargo dependency PRs are actually exercised. Device-only RustDesk tests are marked ignored and do not run in CI.

## Independent upstream checks

`Upstream dependency watch` runs daily at 05:23 UTC and supports manual dispatch. It reads pins from repository files without executing downloaded package code. It reports:

- **Every entry in `platform/sources.lock`, `soc/sg2002/sources.lock` and `soc/ax630c/sources.lock`**: Linux, Buildroot, U-Boot, OpenSBI, Sophgo SDK/drivers/media/sensors, AIC8800, json-c, miniz, inih, tinyalsa, zlib-ng, Opus, BusyBox devmem source, wireless-regdb, the server's libraries (libwebsockets, glaze, rapidyaml, libdatachannel with libjuice, libsrtp, usrsctp and plog, libjpeg-turbo, libspng, xz, zstd, live555, curl, Transmission), Node, pnpm and Alpine minirootfs.
- **All direct npm dependencies** (the web interface and the documentation site), including dev dependencies and npm aliases, against registry `latest`, independently of cooldown or whether Dependabot can produce a lockfile update. Indirect frontend packages remain owned by Dependabot/security alerts. Unrecognized version ranges fail visibly instead of being skipped.
- **Buildroot stable releases only**, including stable point releases. The LLVM build takes musl's compatibility headers and the f2fs-tools patches from that release, and its PR also updates the archive name and digest in `soc/sg2002/llvm`; master snapshots, release candidates and per-recipe development changes are not reported or proposed separately.
- **All stock Alpine dependencies named in local APKBUILD `depends`/`makedepends`**, plus optional VPN packages and the core BusyBox and APK tools. Stable main/community availability is checked, for the optional VPN packages too. Installed device versions are not inspected.
- **RustDesk stable protocol reference**, paired with the hbb_common submodule commit from that release (never hbb_common/main).
- The vendor kernel reference, the Sophgo conversion container and the supported .NET LTS build channel. Host tools installed from runner distribution repositories follow that distribution.
- PawnIO, acme.sh, iPXE and netboot.xyz release channels. PawnIO is embedded at add-on build time. The other three are fetched when their features are used.
- The latest dated MCP specification tag against the newest version the native server speaks (`version_new` in `server-cpp/src/ai/mcp.cpp`, 2026-07-28: `server/discover` and per-request `_meta`). The original C++ port used Go SDK v1.8.0 as a reference. The retired Go branch pins v1.9.0. The C++ server has no SDK dependency. Its `initialize` answer for the older versions defaults to 2025-11-25.

**musl:** the watch reads stable tags from the ifduyue mirror of upstream Git. The build verifies the pinned upstream archive. Alpine's patches in
`platform/musl` (from aports `main/musl` of the Alpine branch) are followed
by hand: a new Alpine musl revision means adding its patches
(`firmware/alpine/packages/README.md`, "musl in place of Alpine's musl").

**inih and miniz:** monitor published stable GitHub releases, resolving each
release tag to its exact commit. Keep the existing post-release pins until a
stable release contains them: inih `2bbdec4a` includes fixes after r62, and
miniz `2948eeba` includes fixes after 3.1.2. An older release is reported as
`pinned ahead` and does not create a PR or roll back fixes. Divergent release
history produces a review notification without rewriting pins. Branch-tip
commits and prereleases do not qualify as release updates.

**tinyalsa and Arm Optimized Routines cadence:** monitor commits on the upstream default branch quarterly, at 05:41 UTC on January 1, April 1, July 1 and October 1. Both reports and draft PR discovery skip them in daily runs; the quarterly run checks only them. Manual dispatch and CLI runs default to all sources; use --cadence daily or --cadence quarterly to select a group. Commits are tracked because upstream releases are infrequent (tinyalsa) or only tags (Arm Optimized Routines, for the C library of the Pro).

**ZeroClaw** is pinned in its add-on recipe (`firmware/alpine/packages/nanokvm-zeroclaw/APKBUILD`); the publisher proposes new upstream releases there, and its build profile is recorded again after an update (see the recipe's README).

**Linux release policy:** the kernel.org feed is filtered to point releases `X.Y.Z` with `Z >= 1`. Initial series releases (both `X.Y` and `X.Y.0`) and release candidates are skipped. For example, `7.3` / `7.3.0` do not replace `7.2.11` as an update candidate, but `7.3.1` does. A series' first release can still be pinned by hand (a pin of `7.3` builds as `7.3.0`); the publisher then proposes `7.3.1` with the release name and kernel version moved together. This filter applies only to Linux; other components retain their own release policies. Kernel candidates also produce draft PRs through the separate kernel publisher described below, rather than native Dependabot.

Errors fail the workflow and remain explicit in the report. The report job has no write permissions. GitHub tag listing is paginated; exceeding its bounded scan is an error rather than an incomplete claim of the latest version. Pinned-ahead results never trigger a downgrade.

## Automatic kernel PRs

The independent kernel job runs on main with the same daily schedule, even if an unrelated upstream check fails. It uses the same Linux version filter and creates a draft PR for each eligible newer version. It updates the archive URL/SHA-256 from kernel.org's HTTPS checksum list, both source manifests, build version/extraction paths, fixed build date, config heading and current README versions. It does not modify main.

A version has a dedicated branch and at most one PR. Later runs leave open or closed PRs and maintainer edits alone; closing a proposal rejects that version. A newer version can create a new proposal. A retry after branch creation can finish opening the missing PR without rewriting the branch.

These are source-update proposals: kernel patches, olddefconfig changes, drivers and device behavior still require review, a build and a device test. The Release build workflow comments on such a PR with the outputs it changes; they must be tested on a device before merging. No kernel build, signature verification, automatic merge or deployment is claimed.

The publisher jobs have contents/pull-requests write permissions; the report job remains read-only. Repository Actions settings must allow GitHub Actions to create pull requests; default token permissions remain read-only. It uses GITHUB_TOKEN without a personal token. GitHub can require a maintainer to select **Approve workflows to run** on these PRs before CI starts ([GitHub behavior](https://docs.github.com/en/actions/how-tos/write-workflows/choose-when-workflows-run/trigger-a-workflow#triggering-a-workflow-from-a-workflow)).

Run `python3 scripts/propose-kernel-update.py` for a read-only preview; `--publish` explicitly enables draft PR creation.

## Native dependencies and integration notifications

The scheduled workflow starts on `main` at 05:23 UTC. The report and proposal jobs use `main`. Tinyalsa uses the quarterly schedule described above. The `pull_request` policies in `.github/upstream-watch.json` select the sources below.

| Sources | Draft PR behavior |
|---|---|
| U-Boot, OpenSBI, Buildroot, zlib-ng | Update source pins; local patches/configuration and output hashes still require validation. |
| nanokvm-llvm | Every new commit of its `main`: `backend=` and the archive's SHA-256 in `platform/llvm/fetch` (mode `llvm-pin`). CI rebuilds with the new compiler; re-record an execution profile in the same PR if the compiler changed the code before instrumentation (the PR body says how to tell). |
| AIC8800, Sophgo osdrv/cvi_mpi/sensors, Sipeed SDK | Update the commit and the exact selected Git tree/blob IDs. **AIC8800 tracks radxa-pkg/aic8800.** Commits with unchanged selected paths do not create a PR. |
| json-c, miniz, inih, Opus, Transmission, tinyalsa, wireless-regdb, BusyBox devmem | Update source commits or archive URLs and SHA-256, plus companion metadata and archive/extraction paths where applicable. |
| Node.js, pnpm, Alpine minirootfs | Update archive pins; pnpm follows the `latest` tag of the `pnpm` package, because that of its platform packages is not kept up; Node stays in the selected major and minirootfs in the selected Alpine branch. |
| libwebsockets, glaze, rapidyaml, libjpeg-turbo, libspng, xz, zstd, CUPS | Update the source URL and SHA-256. Check the local patches, including the USB printer changes for CUPS. |
| live555 | Request review of the latest release on live555.com, with one PR open at a time: releases can be a day apart, live555.com keeps only the latest archive, and mirrors can be behind. Compare the source with the official archive. |
| libdatachannel with libjuice, libsrtp, usrsctp and plog | One daily check and one draft per stable libdatachannel release. Resolve all four gitlinks at that release commit and verify their repositories and trees. The parent pin covers the unpacked archive, which omits all gitlinks, including unused dependencies. A missing or unexpected submodule produces a review notification with no partial changes. Check the local WebRTC patches before merging. |
| curl, musl | Request review of the build-time curl pin against Alpine’s runtime libcurl, or of musl against Alpine patches, ABI and toolchain requirements. |
| OCR converter image, MCP specification, Windows sensor .NET LTS | Request review before changing the toolchain or protocol. |
| PawnIO, acme.sh, iPXE, netboot.xyz, NumPy | Notify on changes from the recorded channel baseline. Keep floating inputs and the NumPy ABI constraint intact. |
| Alpine branch migrations | Open an integration notification: version guards, local patches and system migrations need deliberate work. |
| RustDesk + hbb_common | One integration notification per stable RustDesk release, recording its exact commit and bundled hbb_common gitlink. No prereleases or standalone hbb_common branch updates; active protocol pins change only after review and testing. |
| Sophgo kernel reference | Open an integration notification for the new reference. |

**Buildroot policy:** only newer stable release archives create PRs, for example 2026.08.1 or 2026.11. RCs, snapshots, master commits and individual recipe diffs are excluded from both reports and PR creation. The parts the LLVM build takes from it are reviewed with the release upgrade.

Pin-update PRs hash downloaded archive bytes over HTTPS without extracting or executing them; this does not claim upstream signature verification. Git inputs resolve full commits and selected object IDs. If preparation cannot complete, the bot creates a review-only notification carrying the error, with no partial pin changes, and the job reports failure. Failed upstream discovery remains an error rather than “up to date”; other components continue to be processed.

Every proposal includes a small `.github/upstream-candidates/<component>.json` record and is a draft. **Review-only PRs do not change an active dependency.** Their record preserves the candidate, links and integration work; merging it acknowledges the notification, not completion of an upgrade. Active pins must be updated and validated separately before calling the dependency upgraded.

Candidate branches use `deps/upstream-<component>-<digest>`. Linux uses `deps/upstream-linux-<version>`. The bots recognise a candidate by the branch name after its prefix. A rerun preserves open PRs and manual edits; closed proposals are not recreated. Changed candidates may create new PRs. Merged candidate records also suppress repeated notifications. Neither publisher rewrites existing proposal branches, enables auto-merge, installs software, nor changes recorded output hashes.

Stock Alpine APK updates remain report-only. Dependabot continues owning normal npm, Cargo, Rust toolchain, Actions, pip and NuGet updates. Linux keeps its dedicated first-point-release policy.

For a read-only preview, run `python3 scripts/propose-upstream-updates.py` from a `main` checkout. Add --publish to create PRs, and optionally --output /tmp/upstream-candidates.json to save the result summary.

## Which BusyBox and QEMU?

The installed operating system uses **stock Alpine BusyBox** and the source-built **nanokvm-openssl3** package, updated through signed APK repositories. OpenSSL follows its pin in `platform/sources.lock`; see [component build profiles](COMPONENT-BUILD-PROFILES.md).

There are two separate build inputs: Buildroot's BusyBox for the early-boot initramfs, and the standalone BusyBox source used to build only `devmem` for the vendor media library. They do not replace Alpine's BusyBox.

`qemu-riscv64` runs riscv64 Alpine programs and package-install scripts on the x86-64 build host. It is not installed on NanoKVM and not pinned: the build uses the host's `qemu-user` package, updated with the host.

## Preventing coverage drift

`python3 scripts/check-upstream.py --inventory` validates that:

1. Every tracked npm, Cargo, Rust toolchain, pip, NuGet and Docker manifest, and every local composite action, has a matching Dependabot directory on the default branch. A new Go module also requires an explicit monitoring decision.
2. The dependency lists of the shared and chip-specific Alpine recipes can be read.
3. Every platform source-lock entry has exactly one monitor owner.
4. Every explicitly selected Buildroot package has a monitored recipe or a declared feature relationship.
5. Each monitored source has a PR policy or an explicit report-only reason. Linux has its own publisher.
6. Source-pin expressions resolve unambiguously; frontend dependency syntax is understood.

The same contracts run in CI (`Init scripts and tooling`) on every pull request and push to main. Adding a new input without its monitor fails CI. New Ruby/PHP/Maven manifest families also fail visibly until coverage is implemented.

This is comprehensive coverage of the declared inputs above, **not a claim to discover every upstream vulnerability or unversioned binary**. Transitive native recipes are maintained through Buildroot; the watcher does not independently audit every C library's upstream/CVEs. Vendor blobs follow their SDK source pins; local patches require review. Files that are not active manifests or build inputs are not tracked. Additions must be reflected in the coverage contracts.

## Validation and integration

Run `python3 scripts/check-upstream.py --output report.md` for a live read-only report. The command is read-only: GitHub credentials are used only for API reads, and the report job has only `contents: read` permission. The separate publisher jobs have narrowly scoped write permissions.

Dependency availability does not prove compatibility. Native changes need matching hashes, preservation of local patches, rebuilds and relevant validation. Node major changes, Alpine branch migrations, firmware and module ABI changes remain explicit decisions. Actual package installation verifies APK signatures; the watcher only reads metadata over HTTPS.

References: [Dependabot configuration](https://docs.github.com/en/code-security/reference/supply-chain-security/dependabot-options-reference), [supported ecosystems](https://docs.github.com/en/code-security/reference/supply-chain-security/supported-ecosystems-and-repositories), [default cooldown](https://github.blog/changelog/2026-07-14-dependabot-version-updates-introduce-default-package-cooldown/).
