# AsoduPort Release Automation

This document describes how AsoduPort macOS releases are versioned, built,
packaged into a DMG, and (optionally) published to GitHub. All tooling lives in
`Scripts/`: `publish_release.zsh` is the one-command GitHub entry point and
`release.zsh` implements packaging/publishing. The conventions follow the
mimiNavigator release scripts, adapted to this Rust/GPUI workspace.

## Versioning

Two version numbers exist side by side:

| Number | Where it lives | Format |
| --- | --- | --- |
| Cargo workspace version | `Cargo.toml` (`version = "0.1.0"`) | Three-component SemVer. Never modified by the release tooling. |
| RELEASE version | `gui/resources/release_version.asc`, git tags `v*`, `Info.plist` | Four components: `<major>.<d>.<d>.<d>`, e.g. `0.1.0.1`. |

The last three RELEASE components are single digits `0`–`9` and **carry at 9**:

```
0.1.0.0 -> 0.1.0.1    0.1.0.9 -> 0.1.1.0    0.1.9.9 -> 0.2.0.0
0.9.9.9 -> 1.0.0.0    9.9.9.9 -> 10.0.0.0
```

`Scripts/next_release_version.zsh [version]` prints the next RELEASE version:

- With an explicit argument (leading `v` optional) it increments that version.
  A three-component input such as `0.1.0` is normalized to `0.1.0.0` first.
- With no argument it uses the highest git tag matching `v[0-9]*`; when no such
  tag exists it falls back to the seed file `gui/resources/release_version.asc`
  (initialized to `0.1.0.0`).

### Build numbers

Every release run reserves a monotonic build number
(`Scripts/reserve_release_build.zsh`):

- The authoritative counter lives in the git common directory
  (`.git/asodu-release-build`), so it survives stamp restores and is shared
  across linked worktrees. Access is serialized with `zsystem flock`.
- `gui/resources/release_build.asc` (initialized to `0`) is the tracked seed
  floor: a fresh clone can never reuse a build number at or below the seed.
- `ASODU_RELEASE_BUILD` (or legacy `RELEASE_BUILD`) is an explicit floor: a
  higher value wins, a lower value is ignored. The counter never moves backward.

This automatic counter is authoritative for a persistent local checkout. CI
runners are ephemeral, so **CI publishing requires an explicit positive `build`
input / `ASODU_RELEASE_BUILD` floor** chosen above every previous local and CI
build. The release stops if reservation does not produce exactly that requested
build rather than silently substituting another number. The workflow fetches
full tag history for automatic RELEASE version selection; it does not pretend a
fresh runner counter is globally monotonic.

In `Info.plist`, `CFBundleShortVersionString` is the four-component RELEASE
version and `CFBundleVersion` is the build number.

## Building a local DMG

```sh
zsh Scripts/release.zsh                # auto version + next build number
zsh Scripts/release.zsh 0.1.0.1        # explicit version
zsh Scripts/release.zsh --allow-dirty  # local run with uncommitted changes
```

The default is **local only**: nothing is tagged, pushed, or uploaded.
`ASODU_RELEASE_LOCAL_ONLY=1` is accepted as an explicit local-only marker.

The script:

1. Runs preflight checks (Rust `1.101.0` toolchain via `rustup`, git state).
   A dirty working tree is rejected; for local packaging only, pass
   `--allow-dirty` (or set `ASODU_RELEASE_ALLOW_DIRTY=1`).
2. Computes the next version and reserves the build number.
3. Stamps `gui/resources/release_version.asc`, `release_build.asc`,
   `curr_version.asc`, and `release_date.asc`. The human-readable stamp contains
   version/build/date, never the builder's hostname. Restoration runs only
   after a complete backup; a partial backup cannot delete originals, and a
   failed restore preserves its backup for manual recovery.
4. Builds with `rustup run 1.101.0 cargo build --release -p asodu-gpui` and
   verifies the binary.
5. Stages a real `AsoduPort.app` (see below) and verifies the exact five named,
   non-empty `asodu-vector-1` slides plus `asodu-animations-1` metadata with
   `Scripts/verify_release_bundle.zsh`.
6. Signs the app (ad-hoc by default; see [Signing](#signing)).
7. Creates a compressed UDZO DMG with an Applications symlink, the old-paper
   ASODU vector background (`Scripts/dmg_background.svg`), and a volume icon
   when available. Both `diskutil image` and `hdiutil` backends are supported.
8. Copies the artifacts to `build/release/` (git-ignored):
   `AsoduPort-<version>.dmg` and `AsoduPort.app`.

Mounts and staging directories are cleaned up via traps on exit, interruption,
or failure. For quick packaging iteration, `ASODU_RELEASE_SKIP_DMG=1` stops
after the signed `.app` is collected (never combinable with `--publish` or
`--notarize`). On a headless Mac or CI runner, `ASODU_RELEASE_SKIP_FINDER=1`
keeps UDZO creation, background, icon, signing and verification but skips the
Finder AppleScript styling step.

### App bundle layout and data files

```
AsoduPort.app/Contents/
  Info.plist                     # version, build, bundle id, minimum macOS
  PkgInfo
  MacOS/
    AsoduPort                    # generated launcher (CFBundleExecutable)
    asodu-gpui                   # native binary
  Resources/
    AppIcon.icns                 # when available
    release_version.asc          # stamped version seeds
    release_build.asc
    curr_version.asc
    release_date.asc
    data/                        # copies of the canonical data files
      asodu.db                   # seed database (read-only inside the bundle)
      animations.json
      slides/*.json
```

The generated launcher (`Contents/MacOS/AsoduPort`):

- sets `ASODU_DATA_DIR` to `Contents/Resources/data` (read-only resources),
  unless already set;
- sets `ASODU_DB` to `$HOME/Library/Application Support/ASODU Port/asodu.db`,
  unless already set;
- on **first launch only**, creates that directory and seeds the bundled
  `data/asodu.db` there **only if the destination does not exist** — subsequent
  launches preserve the user database;
- serializes first launch with `zsystem flock`, copies to a unique temporary
  file in the destination directory, and installs it with an atomic no-clobber
  hard link; interrupted or concurrent copies never expose a partial DB;
- never opens or writes the seed database inside the `.app` bundle. Overrides
  must be absolute normalized paths outside the whole app; `.`/`..`, symlinked
  parents, final symlinks, non-regular files, and bundled-seed hard links are
  rejected after physical path resolution;
- execs the native binary.

The bundle is self-contained: it does not reference the source checkout (or any
other absolute development path) at runtime — the verifier rejects such references.
Canonical data files are only ever copied, never used as write fixtures.

## Signing

Local builds are ad-hoc signed. For a Developer ID release set:

```sh
export ASODU_SIGN_IDENTITY="Developer ID Application: Your Name (TEAMID)"
export ASODU_TEAM_ID="TEAMID"
# optional:
export ASODU_ENTITLEMENTS="/path/to/entitlements.plist"
```

The identity must exist in an unlocked keychain (`security find-identity -v -p
codesigning`). The app is signed with hardened runtime (`--options runtime`)
and a secure timestamp; the team identifier is verified against
`ASODU_TEAM_ID`. The DMG container is signed too. No identity, team, or
credential is hardcoded anywhere.

## Notarization (optional)

```sh
zsh Scripts/release.zsh --notarize
```

Notarization fails early and actionably unless a signing identity and notary
credentials are present. Two credential styles are supported:

- **Keychain profile** (local Mac): `export ASODU_KEYCHAIN_PROFILE="AC notary"`
  after storing credentials once with
  `xcrun notarytool store-credentials "AC notary" --apple-id … --team-id … --password …`.
- **API key** (local or CI): `ASODU_NOTARY_KEY` (the `.p8` file contents),
  `ASODU_NOTARY_KEY_ID`, and `ASODU_NOTARY_ISSUER`.

CI requires the complete API-key triple and a Developer ID `.p12` plus its
password for both publish and notarize-only runs. Keychain-profile-only CI
notarization is rejected because profiles do not exist on clean runners.

The DMG is submitted with `xcrun notarytool submit --wait`, then stapled,
validated (`xcrun stapler validate`), and assessed with `spctl`.

## Publishing to GitHub

```sh
zsh Scripts/publish_release.zsh              # auto version + automatic upload
zsh Scripts/publish_release.zsh 0.1.0.1      # explicit version
```

The wrapper always enables publishing. If `ASODU_SIGN_IDENTITY` is unset, it
auto-selects **exactly one** `Developer ID Application` identity from the
macOS keychain and extracts the team ID from its name. Missing or multiple
identities stop before building; set `ASODU_SIGN_IDENTITY` and `ASODU_TEAM_ID`
explicitly to override detection. It then computes the version/build, creates
the signed DMG, pushes the annotated tag, uploads the asset, and verifies that
GitHub reports it as `uploaded`.

Notarization is not implied. Pass `--notarize` only when the separate notary
credentials described above are configured. The lower-level equivalent is
`zsh Scripts/release.zsh [--version] --publish`.

Publishing additionally enforces:

- a clean working tree (no `--allow-dirty`), on branch `main`
  (`ASODU_RELEASE_BRANCH` overrides);
- `gh` installed and authenticated (`gh auth login` or `GH_TOKEN`);
- `origin` matching `ASODU_REPO` (default `senatov/AsoduPort`);
- a signing identity (`ASODU_SIGN_IDENTITY`) and `ASODU_TEAM_ID`;
- the version following the automatic sequence (override with
  `ASODU_RELEASE_VERSION_SKIP=1`);
- no existing local/remote tag `v<version>` or GitHub release. With
  `ASODU_RELEASE_CLOBBER=1`, an editable existing release may be rebuilt only
  when its local and remote tags already point to the same `HEAD`; tags are
  never moved and immutable releases are rejected.

It then creates an annotated tag `v<version>`, pushes the tag, and creates the
GitHub release with the DMG (release notes from `ASODU_RELEASE_NOTES_FILE` or a
generated summary). `ASODU_RELEASE_LOCAL_ONLY=1` conflicts with `--publish` and
is rejected. The branch itself is never pushed by the script.

After any successful run (local or published), the version seeds in
`gui/resources/` have advanced — review and commit them:

```sh
git add gui/resources/release_version.asc gui/resources/release_build.asc
git commit -m "Release 0.1.0.1 (build 42)"
```

## Tests

```sh
zsh Scripts/test_release_automation.zsh
```

The test suite builds a throwaway git repository under `/tmp`, copies the
version/build scripts and seed files into it, and checks version carry,
default version selection (seed file vs. tags), self-increment after stamping,
build monotonicity (counter, seed floor, explicit floors, restore safety,
concurrent reserves), hostname-free stamps, injected partial-backup failure,
launcher path/alias rejection, six concurrent first launches with a 16 MiB
seed, temporary-file cleanup, automatic signing-identity/team detection,
ambiguous-identity rejection, and explicit signing overrides. Publisher tests
use a mock `release.zsh` and never contact GitHub. The suite never touches the
real checkout, its git common directory, or the canonical data files. Bundle
verification is also tested against a complete packaged app and an intentionally
incomplete copy.

## CI workflow

`.github/workflows/release.yml` runs on `workflow_dispatch` **only** — there
are no push or tag triggers, so a tag can never publish accidentally.

Inputs:

| Input | Default | Meaning |
| --- | --- | --- |
| `version` | empty | Explicit four-component version; empty auto-increments from full tag history. |
| `build` | empty | Positive monotonic build floor; **required for publish** on ephemeral runners. |
| `notarize` | `false` | Notarize and staple the DMG (requires signing + complete API-key secrets). |
| `publish` | `false` | Tag, push, and create the GitHub release (requires signing + repo secrets). |

The workflow checks out full tag history, pins Rust `1.101.0`
(`rustup toolchain install 1.101.0`, and the script builds via
`rustup run 1.101.0 cargo`), installs `librsvg` when `rsvg-convert` is absent,
runs the fixture tests, builds the DMG on `macos-15` (arm64), and always uploads
it as the `asoduport-dmg`
artifact. Publishing is disabled by default; when enabled, the workflow fails
clearly unless the required secrets exist (secret values are never printed),
imports the signing certificate into an ephemeral keychain, and only allows
publishing from `main`.

Required secrets for CI publishing/notarization:

| Secret | Needed for | Description |
| --- | --- | --- |
| `ASODU_RELEASE_TOKEN` | publish | PAT with `contents: write` on the repo (the default `GITHUB_TOKEN` stays read-only). |
| `ASODU_SIGN_IDENTITY` | publish, notarize | Full codesign identity string, matching the imported certificate. |
| `ASODU_TEAM_ID` | publish, notarize | Apple team ID. |
| `ASODU_SIGNING_CERTIFICATE_P12` | publish, notarize | Base64-encoded Developer ID `.p12`. |
| `ASODU_SIGNING_CERTIFICATE_PASSWORD` | publish, notarize | Password for the `.p12`. |
| `ASODU_NOTARY_KEY` / `ASODU_NOTARY_KEY_ID` / `ASODU_NOTARY_ISSUER` | notarize | App Store Connect API key (`.p8` contents, key id, issuer id). Keychain profiles do not exist on CI runners. |

## Repository conventions

- Generated `gui/resources/curr_version.asc` and `release_date.asc` stamps are
  git-ignored. The `release_version.asc` and `release_build.asc` seed floors
  stay tracked and are reviewed/committed after each successful release.
- This guide is linked from `README.md`.
- A pre-rendered `gui/resources/AppIcon.icns` may be added to the repository;
  otherwise the icon is rendered from `gui/assets/asodu.svg` at packaging time
  when `rsvg-convert` and `iconutil` are available (`brew install librsvg`).
