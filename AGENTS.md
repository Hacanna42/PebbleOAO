# PebbleOS

PebbleOS is the operating system running on Pebble smartwatches.

## Organization

- `docs`: project documentation
- `drivers`: hardware drivers
- `pebble`: the Pebble application, the watch firmware built on PebbleOS
- `resources`: firmware resources (icons, fonts, etc.)
- `samples`: other applications built on PebbleOS, e.g. `hello_world`
- `sdk`: application SDK generation files
- `subsys`: OS subsystems, e.g. logging
- `tests`: tests
- `third_party`: third-party code in git submodules, also includes glue code
- `tools`: a variety of tools or scripts used in multiple areas, from build
  system, tests, etc.
- `tools/libs`: Python packages used in multiple areas, e.g. log dehashing,
  console, etc.
- `tools/libs/pbl-cli`: the `pbl` developer CLI
- `tools/cmake`: generators the CMake builds shell out to
- `sdk/waftools`: waf plugins bundled into the SDK app developers build with

## Documentation

Contributor documentation lives in `docs/` (published at
https://pebbleos.readthedocs.io). Prefer pointing to or extending those
pages over duplicating knowledge here: `docs/community/contributing.md`
(DCO, commit and AI-usage rules), `docs/pbl/` (the `pbl`
CLI, one page per command, and `extending.md` for how to extend it),
`docs/sdk/exporting.md` (SDK export machinery),
`docs/development/emulation/emulator.md` (emulator workflow),
`docs/development/tests/integration.md` (pytest suite on QEMU and devices).

## Code style

- clang-format for C code, the version pinned in `requirements.txt`; other
  versions format some lines differently and fail CI
- ruff for Python code
- Keep code comments short and concise. Extended descriptions can be kept in
  the Git commit message.
- Do not put references to issues in the code, only add those to the Git commit message.

## Logging

- `PBL_LOG_WRN` / `PBL_LOG_ERR` are for warnings and errors — use them as
  the names suggest.
- Default to `PBL_LOG_DBG` for routine lifecycle / state-transition logs.
  Reserve `PBL_LOG_INFO` for events that genuinely warrant attention in a
  default-level log capture; if a code path can fire repeatedly under
  normal use (e.g. play/pause spam, frequent state changes), it must not
  log at INFO.

## Firmware development

- Configure: `pbl configure --board BOARD_NAME`

  - Board names can be obtained from `pbl configure --help`
  - `-DCONFIG_RELEASE=y` enables release mode
  - `-DCONFIG_MFG=y` enables manufacturing mode
  - `--variant=normal|prf` selects build variant (default: normal)

- Build firmware: `pbl build`
- Run tests: `pbl test`

## Hardware on this host

- `pbl lab --json` lists the watches, power supplies and dongles wired to
  this host (from its lab file), whether their ports are there, which one
  runs the build, and which session holds each port. Check it instead of
  guessing serial ports; device commands take their ports from it.
- `pbl power on` powers the build's watch from its lab supply and keeps it
  powered in the background until `pbl power off`; meanwhile
  `pbl power measure --json`, or `start`/`stop` around other work, measure
  its current. Power it off when done: it blocks itest on that watch. See
  `docs/pbl/power.md`.
- A port held by another session is in use: wait, with `--wait [SECONDS]` on
  the command, or ask, never kill the holder. See `docs/pbl/lab.md`.

## Submodules in agent workspaces

The submodules are large. In disposable or isolated agent workspaces, do not
initialize every submodule recursively. Initialize only the submodule needed
for the current build or task, using a shallow clone:

```
git submodule update --init --depth 1 -- path/to/submodule
```

Add `--recursive` only when that specific submodule requires its own nested
submodules. If a task needs submodule history, deepen only that submodule.
Workspace providers should reuse local Git object stores and copy-on-write
checkouts when available; agents must not symlink a writable submodule checkout
from another workspace because that breaks workspace isolation.

## Adding a new SDK function

Exposing a function to third-party apps requires three coordinated changes
(applib wrapper + syscall, `exported_symbols.json` registration, SDK
revision bump) — the firmware build alone won't surface it to apps. Follow
`docs/sdk/exporting.md` whenever an `applib/` function should
become callable from user apps.

## Git rules

- `origin` keeps only the default branch (`main`). Versions live in tags and
  GitHub releases; do not push release, backup or merge branches.
- Work on short-lived local branches and delete them, locally and on `origin`,
  as soon as they are merged. GitHub deletes merged pull request branches
  automatically.
- Sync upstream on a local `sync/upstream-YYYYMMDD` branch, merge it into
  `main`, then delete it. If something needs keeping, use an annotated
  `archive/<name>` tag instead of a branch.
- Do not mirror upstream branches or pull requests into `origin`. Read them
  from `upstream`; to port one, `git fetch upstream pull/N/head:port/prN`, work
  there and delete it after merging.
- Before deleting a branch that has commits not in `main`, tag it
  `archive/<branch>` and push the tag.
- Remove agent worktrees and their branches when the task ends.
- Keep build output in `build/` (or another ignored path outside the tree);
  do not leave `build-*` directories next to it.

## Marie release conventions

- Release titles use `v<upstream-base>-ver<NNN>-<snack name>`, starting with
  `v4.37.0-ver001-ang butter bread`. Use hyphens instead of spaces in Git tags.
- Keep the ASCII Git tag at most 31 bytes and build releases from the exact
  annotated tag. Firmware metadata has a 32-byte field including its terminator.
- Increment the custom version globally for every new release, including
  prereleases. Do not reset it when the upstream base version changes.
- Release names start with A, then B through Z, then cycle back to A. From
  `ver018` onward, use **Korean snack names** (한국 과자 이름, e.g. `o-gamza`,
  `papico`) instead of generic desserts, and never reuse an older name.
  A minor fix release keeps the previous release's name and only increments
  the number (`ver015-o-gamza` then `ver016-o-gamza`); the letter advances only
  with a new name.
  Check all GitHub releases, drafts, and tags before assigning a name or number.
- Release notes contain only short, natural Korean changelog bullets in a
  friendly human voice. Do not include installation instructions. Keep detailed
  validation and installation information in development documentation instead.
- Attach only two files to every Marie release: the merged normal obelix_pvt
  Pebble Time 2 firmware `.pbz` (both slots) and the companion Android `.apk`.
  Keep build/debug artifacts, checksums and separate notices out of release assets;
  preserve attribution and license notices in the source and packaged software.
- The first release under this convention reserves `ver001` and
  `ang butter bread` for the Korean/TUMBLED/jamo feature integration.

- Prepare the next name and notes with `python3 tools/marie_release.py prepare
  --base v4.37.0 --dessert "..." --notes /path/to/notes.md`. Keep every record in
  `docs/releases/`; the helper checks remote releases/drafts/tags, the A–Z cycle,
  name reuse and the firmware's 31-character version limit. Choose a familiar
  dessert with a short enough English name rather than truncating the version.
- Release notes are prepared before tagging. Run `python3 tools/marie_release.py check TAG` before publishing and use the
  matching notes file verbatim with the validated Time 2 bundle. Preparation
  does not publish; Marie tags remain excluded from the upstream release workflow.

## Commit rules

Main rules:

- Commit using `-s` git option, so commits have `Signed-Off-By`
- Always add an `Assisted-by: LLM` trailer; never name the model, tool or vendor
  (no `Co-Authored-By` lines)
- Commit in small chunks, trying to preserve bisectability
- Commit format is `area: short description`, with longer description in the
  body if necessary
- Run `gitlint` on every commit to verify rules are followed
- Follow the pull request and AI rules in `docs/community/contributing.md`

Others:

- If fixing Linear or GitHub issues, include in the commit body a line with
  `Fixes XXX`, where XXX is the issue number.
