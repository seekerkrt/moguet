# Moguet

[日本語](README.ja.md)

<!-- parity:overview -->
## Overview

Moguet is a pacman-first AUR helper for everyday use on Arch Linux. It brings
search, dependency resolution, retrieval, review, build, install, and update
together as a workflow, with per-package source-build preferences where needed.
Package transactions stay with `pacman`, PKGBUILD evaluation and builds with
`makepkg`, and Git objects and transport with `git`. Moguet uses libalpm for
read-only package metadata and relationships, and coordinates the targets,
execution order, review, and validation between those tools.

Moguet is not an official Arch Linux, pacman, or AUR project. It is not an
independent package manager, a complete clone of another AUR helper, or a
replacement for the contracts of pacman and makepkg.

<!-- parity:name -->
## Name and identity

The project and brand name is **Moguet**, pronounced **モグエット**. The
command, binary, package, and XDG application name is
`moguet`; environment variables owned by the project use the `MOGUET_*`
prefix.

The name starts from the Japanese expression *mogu mogu* (もぐもぐ) and the
English diminutive suffix *-let*. The resulting *Mogulet* was shaped toward
French *muguet*, meaning lily of the valley. The flower is small and modest
but poisonous; that combination reflects a small helper that warns about
danger or ambiguity and stops before external mutation when it cannot make an
authoritative decision.

Moguet is a project-specific coined name. Its formal project spelling is
**Moguet**, and its formal Japanese reading is **モグエット**.

Moguet began as a personal project driven by the author's interest in and
learning about Arch Linux and the AUR. It has grown through continued
development and experimentation, including AI-assisted development, and
continues to evolve. Practical everyday use is the aim of v2, with correctness
and regression prevention guiding its conservative design. Automated regression
tests, controlled integration, container validation, and real-package dogfood
provide evidence for that work; they do not promise bug-free software or certify
upstream code as safe. See the [validation policy](https://github.com/seekerkrt/moguet/blob/develop/docs/validation.md).

<!-- parity:status -->
## Project status

As of 2026-12-06, the current released stable version is **[v2.13.0](https://github.com/seekerkrt/moguet/releases/tag/v2.13.0)**.
For the latest published stable, see the [latest GitHub Release](https://github.com/seekerkrt/moguet/releases/latest).
Ongoing development is integrated on `develop`; `main` is the default branch and
stable release line. The source tree's `VERSION`
identifies its build version and may differ from the latest published release.
See [release notes](RELEASE_NOTES.md#moguet-v2120) for the tracking default change
and migration guidance. The capabilities below describe the current implementation.

### Implemented current

- The main everyday AUR-helper workflows: search/info, dependency inspection and
  planning, fetch/review, build/install, repository + AUR update orchestration,
  provider selection, and source-aware routing. Supported split packages and
  mixed dependencies remain subject to the documented route limits.
- Per-package source-build environments have three explicit forms:
  `moguet build <pkg> V=K...` is invocation-local;
  `moguet add-src <pkg> V=K...` / `moguet edit-src <pkg>` manage persistent
  preferences, reused explicitly with `moguet build <pkg> --use-preference`;
  `moguet build <pkg> V=K... --save-preference` promotes only the explicit
  assignments after a successful remote build/install lifecycle. Promotion
  requires explicit assignments and never silently overwrites an existing
  preference. Plain one-off builds do not save. Patch edits have a separate
  authority. See the [source preference contract](https://github.com/seekerkrt/moguet/blob/develop/docs/contracts/source-build-preference-xdg.md).
- Bash / Zsh / Fish context-aware completion includes local sync package-name
  prefixes for plain `moguet -S`, finite typed `--build-mode=` values, and bounded
  delegated `-Q` option tokens from a version-identified upstream snapshot.
  Package lookup is local-only, does not refresh databases, and falls back to
  static completion on provider failure. It does not infer arbitrary pacman
  semantics or cover every operation dynamically.

### Implemented Experimental

**Patch customization is implemented and Experimental.** It includes local
association/listing, AUR association, and upgrade-family discovery with explicit
Apply. On the reviewed ordinary AUR route, accepted content edits to the existing
root `PKGBUILD` and existing top-level `*.install` files can be explicitly saved
as one ordered series, with one patch per changed file, and reapplied to future
upstream updates. Whole-series replay is strict; older PKGBUILD-only records
remain compatible. Persistent add/delete/rename/type/mode changes and arbitrary,
nested, or binary source payloads are unsupported. The local consumer remains
PKGBUILD-only. See the [patch customization contract](https://github.com/seekerkrt/moguet/blob/develop/docs/contracts/patch-customization.md).

Experimental means the public surface, record schema, and selection UX may
still evolve. It does not mean unimplemented or unsafe, and neither review nor
provenance guarantees upstream safety. Patch saving and future Apply require
separate explicit choices.

### Future enhancement

Customization-aware authoritative devel proof/provenance and broader completion
contexts remain follow-up areas beyond the implemented scope. They are not
promises for a particular release. Generic profile abstraction is not an adopted
current requirement.

### Non-goals and limits

Moguet does not reimplement pacman or makepkg, replace `makepkg.conf`, or
automatically edit `/etc/makepkg.conf`. It does not claim complete pacman
compatibility or support for every AUR package or dependency topology. Default
Tab-time AUR network search and persistent configuration writes without explicit
user intent are outside the current contract.

Customization work continues on v2.x. An old v3 planning label does not reserve
the next major version; a concrete breaking change, rebranding, generation reset,
or comparable compatibility reason would require a fresh major-version decision.
Implemented Experimental functionality alone does not imply a major bump. See the
[project stance](https://github.com/seekerkrt/moguet/blob/develop/docs/project-stance.md).

GitHub is canonical and GitLab is a mirror. Moguet being an AUR helper does not
mean that Moguet itself has a published AUR package: the repository PKGBUILD is
a repository-provided packaging path, and there is no published Moguet AUR page.
AUR publication remains a separate decision.
The package provides no `jpacker` command alias. Historical transitions and
release details remain in the
[release notes](RELEASE_NOTES.md) and [migration guide](docs/migration/v1-to-v2.md).

An operation that proceeds directly in another AUR helper may require an
additional confirmation or selection in Moguet. If Moguet cannot establish
that processing can safely continue, it may display a warning or reason and
stop. Review and provenance preserve decisions and their connection to the
actual build/install; neither guarantees the safety of upstream code or packages.

<!-- parity:safety -->
## Design and safety boundaries

- Run `moguet` as a normal user. It invokes `sudo pacman` only for operations
  that require a system package transaction; AUR source retrieval, review, and
  builds do not run as root.
- `pacman` owns package transactions. Moguet uses libalpm to read package
  metadata and relationships and to compare versions for AUR update checks.
  `makepkg` evaluates PKGBUILDs and builds packages, and `git` retrieves AUR
  repositories. Moguet does not reimplement those tools.
- `deps` and `plan` only inspect and present information. They do not clone,
  build, or install. `fetch` clones missing repositories or runs only
  `git fetch origin` for an existing clone; it does not pull, merge, reset,
  advance the working tree, build, or install.
- Repository metadata failure is distinct from confirmed absence. Auto `-Si`
  falls back to AUR only after confirmed absence; a failed target is reported
  and excluded while independent targets continue. `revert` checks repository
  metadata before deleting each preference, preserving failed targets and
  grouping successful repository targets into the existing reinstall.
- Ordinary AUR searches discard results from non-2xx HTTP responses, explicit
  RPC errors and empty bodies. A warning goes to standard output for each failed
  term. An empty results array needs no warning. Other terms continue and a
  successful repository search or a valid AUR match gives exit status zero.
  Before a refresh, these response failures stop the operation before elevation.
- Each AUR RPC request has 10 seconds to connect and 30 seconds in total,
  including connection time. Even a response that keeps arriving slowly can
  time out. An update check marks the affected batch as unavailable and
  continues with later batches. Multiple requests can take more than 30 seconds
  altogether. Press `Ctrl+C` to interrupt the wait.
- AUR info shows an unavailable installed state with a warning instead of
  reporting `no`. Auto search derives `[installed]` only from a successful
  foreign inventory; unavailable inventory produces a warning and omits the
  annotation. These optional annotations do not change the search/info success
  policy. AUR-only search does not query installed or repository metadata.
- Dependency edges retain the typed requirement, source-aware candidate, and
  constraint result. `deps` continues with a warning for `Unsatisfied` or
  `Unknown`; `plan` marks the result incomplete. `Invalid` and `Conflicting`
  fail closed. `fetch`, build, install, upgrade, and local build stop before
  clone, fetch, source mutation, build, sudo, pacman, or transaction work when
  the result is `Unsatisfied` or `Unknown`.
- AUR `Conflicts` and `Replaces` declarations are assessed before build and
  install against installed and planned packages, including provided
  components and versioned relations. Diagnostics distinguish an installed
  conflict from a planned-target conflict and present a matching replacement
  only as a potential impact that requires review. Moguet does not remove a
  package, select a replacement target, or resolve a conflict automatically.
- An unavailable (`Unknown`) or invalid relation assessment fails closed; it
  is never presented as an absence. Only a complete observation that confirms
  no matching current or planned package or provided component releases that
  relation guard. The declaration still exists, and pacman/libalpm remains the
  transaction authority. `-Si` shows the source metadata and explicitly
  defers this stateful assessment to planning and build preflight.
- When multiple provider candidates remain, an interactive TTY lists
  source-aware candidates by number. It accepts one number, multiple numbers
  (`1 3`, `1,3`), inclusive ranges (`1-3`), and exclusions (`^4`, `^2-4`)
  within the resolved repository or AUR candidate set. Enter `a` or `all`
  (case-insensitive) to include every displayed candidate, including those
  that are not installed. Exclusions still apply, as in `all,^2`.
  There is no default.
  Empty input, `q`, `quit`, `cancel`, or EOF cancels; invalid input retries.
- An interactive provider list appends localized `[installed]` when the
  candidate's package name exists in the read-only local package database.
  It leaves not-installed candidates untagged and marks an unavailable lookup
  as `[installed state unknown]` with a warning. This name-only observation
  neither proves provenance or version compatibility nor changes candidate
  order, numbering, or the required explicit choice.
- Non-TTY use and `--noconfirm` do not read provider input from stdin or
  auto-select a candidate. Unselected ambiguity fails closed.
- `moguet -S --select [--needed] <query>` discovers source-aware root package candidates
  from official repositories and AUR. An interactive TTY accepts package
  numbers, space/comma-separated lists (`1 3`, `1,3`), inclusive ranges
  (`1-2,4`), exclusions (`^4`, `^2-4`), and an `@group` selector for a
  displayed official group. Exclusions also apply to expanded groups; there
  is no default, even for one candidate. Provider selection shares these
  numeric forms.
  Empty input, `q`, `quit`, `cancel`, or EOF cancels, and invalid input retries
  against the same candidate list.
- Root package discovery does not query candidates or prompt on non-TTY stdin
  or with `--noconfirm`. After selection and static preflight finish, selected
  repository roots run first in one exact `repository/package` transaction;
  only its success allows selected AUR roots to enter the existing source-build
  lifecycle. A later AUR failure does not roll back the completed repository
  transaction.
- A provider choice can reveal another ambiguous dependency. Interactive planning
  asks about new complete candidate sets and rechecks earlier choices against
  fresh results. Cancelling stops further discovery. Unresolved choices remain
  blocking after at most 32 replans per resolution.
- Provider choices belong only to the current invocation. `deps` and `plan`
  distinguish selected and ambiguous providers; a selected AUR provider's
  PackageBase flows into fetch/build planning, while a selected repository
  provider is introduced as an official `repository/package` dependency. In
  `deps --recursive`, among provided dependencies, only a user-selected AUR
  provider is traversed; unique providers and selected repository providers
  remain terminal.
- Constraint results do not filter, sort, number, recommend, default, or
  auto-select provider candidates, and do not authorize source fallback.
  When selected AUR provider metadata is refreshed, the current matching
  capability is evaluated again and the stale result is discarded.
- Source-build routes keep their route-specific lifecycle. A standalone
  official-repository build uses `PackageBaseSet`; a registered official
  source uses `PackageBaseSet` after `OnlyIfUpdated` preparation. The sync
  repository route remains `SingularCompatibility` with its existing
  `--needed` behavior, while a registered AUR source remains
  `SingularCompatibility` with its existing provider and split-package guards.
- Official-repository source identity comes from the exact configured libalpm
  snapshot. Only a confirmed `NotFound` may fall back to AUR; query,
  configuration, or metadata failure stops. Standalone and registered builds
  build the authoritative PackageBase once, install only the requested
  `Explicit` child, and retain sibling and debug outputs as unselected and not
  installed.
- The registered AUR route offers provider selection only when every candidate
  is from an official repository. A candidate set containing an AUR provider
  remains ambiguous and stops before system or source execution because this
  singular compatibility route cannot schedule that provider's PackageBase.
- Moguet rejects unresolved dependencies, unselected ambiguous providers,
  cycles, blocking conflict/replacement assessments, and unprovable artifact
  identities before the corresponding mutation.
- `--noconfirm` avoids interactive blocking. It is not “yes to everything” and
  does not bypass source selection, planning, identity, conflict, or ownership
  guards, and it never authorizes automatic removal or replacement.
- Moguet-owned boolean confirmations use `[Y/n]` for a Yes default, `[y/N]`
  for a No default, and `[y/n]` for no default. They accept the fixed
  case-insensitive ASCII tokens `y` / `yes`, `n` / `no`, and `q` / `quit` /
  `cancel`. Enter at `[y/n]` warns and re-prompts instead of approving.
  `--noconfirm` uses only a declared default, while non-TTY input may use only
  a safe No; neither turns an approval-required no-default prompt into Yes.
  A question-specific decline and cancellation of the current operation are
  distinct from each other and from actual input, command, or internal
  failure. Cancellation stops later work but does not roll back completed
  phases. See the [interactive confirmation contract](https://github.com/seekerkrt/moguet/blob/develop/docs/contracts/interactive-confirmation.md).
- Multi-phase upgrades are not one atomic transaction. A failure stops later
  work but does not roll back an already completed package transaction. If
  cleanup fails after installation succeeds, inspect the result before
  retrying; the package may already be installed. In `upgrade-all`, provider
  selection for the filtered AUR phase occurs before clone, build, pacman, or
  sudo work in that phase, but earlier phases may already have completed.
- Exact target-less `moguet -Syu` / `moguet -Su` is also sequential: normally it completes the official
  repository system upgrade first, then obtains a fresh installed-foreign/AUR
  inventory and performs the normal AUR update. Before repository mutation,
  a read-only preflight reports possible repo/AUR exact-version locks; the same
  evidence is shown by `--dry-run -Syu`. It uses current local/sync databases
  without refreshing them, so candidates can change during the update. Partial
  or failed observation is reported separately and does not change transaction
  policy or grant execution authority. A repository failure leaves
  the AUR phase unattempted. As with `upgrade-all`, a best-effort read-only
  scan may append possible repository/AUR exact-version-lock evidence after
  failure, including replacement compatibility or query limitations. This
  does not confirm the failure cause or authorize a coordinated update.
  A complete, unambiguous preflight can also display a read-only coordinated
  transition candidate: temporarily remove the installed foreign consumer,
  perform the repository **system upgrade**, rebuild/install its AUR replacement,
  then verify the exact relation. This requires evidence that removing only that
  consumer preserves installed runtime dependencies, including Provides, and
  retains its known install reason. It is an expected-state snapshot, not
  execution authority or proof of a complete future system state. Execution
  requires explicit confirmation and fresh mutation-time revalidation; this
  non-atomic transition could leave the consumer absent after a later failure,
  with no automatic rollback. Only a `ReadOnlyReady` plan on the actual Auto
  route offers this coordinated execution. Its required `[y/n]` confirmation
  accepts an explicit `yes`; `--noconfirm` and noninteractive input are not approval.
  The replacement must be verifiably newer than the installed consumer both before confirmation and immediately before removal.
  After confirmation the complete observation is freshly rebuilt and must match
  the confirmed snapshot, including versions, requirements, reason and removal
  evidence. A changed state stops before mutation and requires a new invocation.
  Execution removes only that consumer with normal dependency checks, then runs
  the full repository system upgrade. It verifies the actual repository version,
  obtains fresh matching AUR authority, and uses the existing safe build/install
  path for that replacement alone. The built version is pinned, the old Explicit
  or Dependency reason is preserved, and fresh post-state verification checks
  both installed versions and the exact runtime requirement. Any failure stops
  without retry or rollback; completed phases and the observed consumer state
  are reported. Dry-run remains read-only without confirmation or mutation.
  RepoOnly, targeted sync, `upgrade-all` and non-ready plans keep their existing routes.
  A blocker, execution failure, or cleanup failure
  after repository completion is reported as a non-zero partial outcome; the
  completed repository transaction is not rolled back.

The detailed compatibility and routing contract is in
[docs/compatibility.md](https://github.com/seekerkrt/moguet/blob/develop/docs/compatibility.md),
and adopted design decisions are recorded in
[docs/decisions.md](https://github.com/seekerkrt/moguet/blob/develop/docs/decisions.md).

<!-- parity:installation -->
## Installation

### Build requirements

- An Arch build environment with `base-devel` preinstalled; its current
  members provide the C++ toolchain, `pkgconf`, and GNU gettext development
  tools
- `cmake` 3.18 or later; the optional tracked developer preset requires 3.19
  or later
- `pacman`, `pacman-conf`, and libalpm development metadata
- `git`
- `curl`
- `nlohmann-json`
- `tomlplusplus`

Build and inspect the development tree with:

```bash
git clone https://github.com/seekerkrt/moguet.git
cd moguet
make
./moguet --help
```

CMake is the authority for C++ build and install targets, CTest is the
authority for C++ test registration and execution, and the root `Makefile`
keeps the familiar developer shortcuts plus repository-specific validation.
Plain `make` uses `build/cmake-production` with `BUILD_TESTING=OFF`; `make
test` uses `build/cmake-testing` with `BUILD_TESTING=ON`, runs CTest, and then
runs the repository validation layer. Existing focused entries remain
available as `make test-<area>`.

For a repeatable debug/editor configuration, use the tracked developer
preset through its post-success frontend:

```bash
make cmake-dev-configure
cmake --build build/cmake-testing
ctest --test-dir build/cmake-testing --output-on-failure
```

This preset enables `BUILD_TESTING=ON`, a Debug build, and
`CMAKE_EXPORT_COMPILE_COMMANDS=ON`. It exposes that tree's database through
the generated repository-root `compile_commands.json` symlink for clangd and
other editor or analysis tools. `make cmake-dev-configure` runs `cmake
--preset dev-debug` and publishes the link only after the complete configure
and generate process exits successfully. A failed configure or generate
preserves the previous valid publication and publishes nothing on a first
failure. Raw `cmake --preset dev-debug` remains a configure-only CMake entry
and does not publish the root link. `make clean` removes both wrapper-owned
build trees and the root link. CMake Presets require CMake 3.19 or later. The
project remains directly configurable with its declared CMake 3.18 minimum
when the optional preset CLI is not used.

For a packaging-safe dry run, stage the payload outside the live filesystem:

```bash
stage_dir=$(mktemp -d)
make PREFIX=/usr DESTDIR="$stage_dir" install
find "$stage_dir" -type f -print
```

`make install` and `make uninstall` are frontends to the canonical CMake
install graph and its exact `install_manifest.txt`; the destination overrides
shown above are mapped into that graph rather than implemented by a separate
Make install recipe.

Canonical uninstall removes only regular files listed in that manifest and
leaves directories and unrelated files in place. It rejects unsafe owners,
group/other-writable install directories and payloads, leaf symlinks, and arbitrary ancestor symlinks;
the verified filesystem alias `/usr/local/share/man -> ../man` is supported.
Completion and locale defaults still use absolute `/usr/share` destinations
even with `PREFIX=/usr/local`. A manual manifest does not establish pacman
ownership or identify files restored by a later package reinstall. Use pacman
to remove packaged Moguet, and do not run canonical uninstall from an old
manual manifest after restoring the stable package. Use `DESTDIR` or separate
completion/locale destinations when validating coexistence. See the
[install ownership contract](https://github.com/seekerkrt/moguet/blob/develop/docs/development.md#install--package-consumer).

The current development package also installs the private implementation
helpers `/usr/libexec/moguet/moguet-alpm-receipt-helper` and
`/usr/libexec/moguet/moguet-source-artifact-install-helper`. They are separate
package-owned root transaction authorities, not public commands: they are
outside `PATH`, have no man pages, do not accept an executable, state root, or
destination path, and must never be replaced by a helper from a source or
build tree. The source-artifact helper stages only write-sealed validated
artifact bytes into its private root-owned transaction state before a fixed
`pacman -U` hand-off.

For remote AUR packages, `moguet build <package> --rmdeps` starts a cleanup
baseline before dependency installation. Only after the complete build and
artifact installation succeed does it preview the assessed, newly installed
build/check dependencies and ask `Remove build dependencies? [y/N]` (default No).
Explicit Yes is followed by fresh identity, install reason, policy, HoldPkg and
runtime dependency checks. Only the remaining exact candidates enter one
`pacman -R --noconfirm --` transaction. This internal option suppresses a duplicate
pacman prompt after approval; the user's `--noconfirm` does not approve cleanup.
Non-TTY input also cannot approve removal. No / cancel / EOF leave the completed
installation intact. This is not `pacman -Qdt` or broad autoremove.

Cleanup results are separate from build/install results. Nothing to remove,
decline, cancellation and candidates skipped after revalidation return success;
blocked/unavailable cleanup or removal failure returns command status 1 while
preserving and reporting the successful installation. Failures show the attempted
set and known exit status without claiming which packages were removed or retrying.
Ordinary builds without `--rmdeps` start no cleanup flow or cleanup messages.
Dry-run performs no cleanup. Local/repository source builds, `-S --aur`, and upgrade
routes retain their existing rejection boundaries; compatible pacman-only routes
consume `--rmdeps` as a no-op. See the [cleanup contract](docs/contracts/source-build-rmdeps.md).

The v2.0.0 package and its only executable are named `moguet`; it does not
install `/usr/bin/jpacker`. Its payload is disjoint from the jpacker v1.16.0
package, so the metadata intentionally declares no `provides`, `conflicts`, or
`replaces` relationship with `jpacker`. The packages may coexist while the
manual migration and rollback are verified. Their source-preference stores are
separate: Moguet uses its user-owned XDG config authority and does not read or
modify the legacy `/etc/jpacker/package.build/` store. The Moguet package
creates or owns neither user XDG data nor the legacy directory.

The package runtime dependencies are `curl`, `git`, `libalpm.so`, `libarchive`,
`nano`, `pacman`, and `sudo`. The exact `makedepends` set recorded by the
package is `cmake`, `nlohmann-json`, and `tomlplusplus`. Arch package builds assume
`base-devel` is preinstalled; its current membership supplies GNU gettext and
`pkgconf`, so `base-devel`, `gettext`, and `pkgconf` are not listed in
`makedepends`. `git` remains a runtime dependency and is not duplicated there.
gettext supplies the catalog build tools; the runtime binary has no separate
libintl dependency.

Moguet v2.0.0 does not include AUR publication. Do not invent an AUR URL or
install a development payload on the live system. See the
[v1 to v2 Migration Guide](docs/migration/v1-to-v2.md) before changing an
installed system.

### Package installation with `PKGBUILD`

The repository root ships a `PKGBUILD` that packages a published release
rather than the checked-out working tree. Its `pkgver()` reads the version
from the repository's own `VERSION` file and fetches the matching published
Git tag (`v<version>`) as the build source, so it never packages unreleased
working-tree commits.

```bash
git clone https://github.com/seekerkrt/moguet.git
cd moguet
makepkg -si
```

`makepkg -si` builds that tagged release and installs it onto the live
system with `pacman -U` in the same step. This differs from `make` and
`./moguet --help` above, which only build and inspect the development tree
in place and install nothing. The `PKGBUILD` is the canonical production
CMake build/install consumer and configures `BUILD_TESTING=OFF`;
developer C++ test executables, the `EXCLUDE_FROM_ALL` installed
transport fixture harness, and CTest registrations remain in host, CI,
and release validation. This `PKGBUILD` is a repository-provided
packaging path, not an AUR submission; Moguet still has no published AUR
page.

<!-- parity:usage -->
## Basic usage

`moguet --help` is the runtime authority for the current command and option
surface. Command and option tokens never change with the selected locale.

The closed Moguet-owned and intercepted grammar is:

<!-- CLI CANONICAL GRAMMAR BEGIN -->
```text
build [--use-preference] [--save-preference] <pkg> [V=K...]
build --local [--use-patches] <directory> [V=K...]
upgrade
upgrade-aur
upgrade-all
clean
deps [--recursive] <pkg>...
plan <pkg>...
fetch <pkg>...
add-src <item>...
edit-src <pkg>...
list-src
del-src <pkg>...
revert <pkg>...
add-patch <directory> <patch-directory> <patch-file>...
update-patch <directory> <patch-directory> <patch-file>...
del-patch <directory> <package-base>
list-patch
-G <pkg> [--output-dir=DIR]
-Gp <pkg>
-S --select [--needed] <query>
-Syu [--needed]
-Syu --repo [--needed]
-Su [--needed]
-Su --repo [--needed]
```
<!-- CLI CANONICAL GRAMMAR END -->

The exact target-less `-Syu` and `-Su` forms are Moguet-intercepted semantic routes;
the repository-only form still accepts a compatible delegated pacman tail.
Other pacman operation forms remain delegated open grammar, not a Moguet
allowlist. The closed grammar rejects a second bare operand for remote or local
`build`, and rejects target operands for `upgrade`, `upgrade-aur`,
`upgrade-all`, `clean`, `list-src`, and `list-patch`. Inspection and source-maintenance forms
shown with `...` keep their multi-target behavior.

```bash
# Install, search, or inspect packages
moguet -S <pkg>
moguet -S --select [--needed] <query>
moguet -Ss <query>
moguet -Si <pkg>

# Ordinary AUR-helper update: official repositories, then normal installed AUR
moguet -Syu

# Repository-only system upgrade
moguet -Syu --repo

# Update configured source packages, installed AUR packages, or both
moguet upgrade
moguet upgrade-aur
moguet upgrade-all

# Build and install one remote package or one local PKGBUILD root
moguet build <pkg> [V=K...]
moguet build <pkg> --use-preference
moguet build <pkg> CXXFLAGS="-O3" MAKEFLAGS="-j8" --save-preference
moguet build --local [--use-patches] <directory> [V=K...]

# Inspect AUR dependencies and build order without building
moguet deps --recursive <pkg>...
moguet plan <pkg>...

# Retrieve build repositories without building or installing
moguet fetch <pkg>...

# Maintain one or more source-build preferences
moguet add-src <item>...
moguet edit-src <pkg>...
moguet list-src
moguet del-src <pkg>...
moguet revert <pkg>...

# Export one PackageBase checkout or print only its PKGBUILD
moguet -G wezterm-git
moguet -G wezterm-git --output-dir=./exports
moguet -G wezterm-git --output-dir="$HOME/src/aur"
moguet -G wezterm-git --output-dir=/home/user/src/aur
moguet -Gp <pkg>

# Observe every supported mutating route without changing persistent state
moguet --dry-run -S <pkg>
moguet --dry-run -Syu
moguet --dry-run -Syu --repo
moguet --dry-run fetch <pkg>...
moguet --dry-run build <pkg>
moguet --dry-run build --local <directory>
moguet --dry-run upgrade
moguet --dry-run upgrade-aur
moguet --dry-run upgrade-all
```

`-G` exports to the command-start current directory when `--output-dir` is
omitted. `--output-dir=DIR` selects an existing parent directory for that
invocation only; a relative value is resolved from the command-start current
directory, and the validated PackageBase remains the direct-child destination
name. Moguet does not create the parent, follow any symlink component in the
specified path, overwrite an existing destination, or provide its own tilde
expansion. Use `--output-dir="$HOME/src/aur"` or an absolute path instead of
`--output-dir=~/src/aur`. The option is not supported by `-Gp` or other
operations, and only the attached form is accepted.

`--dry-run` is a global observation modifier for the Moguet-owned `-S` install
and system-update routes, `fetch`, remote and local `build`, `upgrade`,
`upgrade-aur`, and `upgrade-all`. It explicitly rejects `deps`, `plan`, `-Ss`,
`-Si`, `clean`, and generic pacman pass-through routes instead of forwarding
the option to pacman. The renderer reports `Ready` or `NoOp` with exit status
0 and `Blocked` with a non-zero status.

Dry-run can perform the same read-only filesystem, network, and exact
allowlisted pacman discovery queries as the production preflight, but does not
write the state log or persistent state, create a cache, workspace, or
worktree, run Git clone/fetch/checkout mutation, run `makepkg --printsrcinfo`
or other local metadata evaluation, produce build output, invoke sudo, start
or mutate through a pacman transaction, acquire a pacman transaction lock,
install packages, or perform cleanup mutation. A local build that needs
metadata evaluation is therefore `Blocked`; it is never guessed ready. The observation
is not reused as an approval token, execution capability, or cached provider
choice: a later actual invocation revalidates current state. The v2.2.0 surface
is human-readable only and adds no JSON or other machine-readable plan schema.

For exact target-less `moguet --dry-run -Syu` / `moguet --dry-run -Su`, the repository system-update
intent and the later normal-AUR transaction intents are shown separately. The
AUR assessment is based on the currently installed state, not the state after
a hypothetical repository transaction. Actual `moguet -Syu` does not reuse
that observation or any prepared capability: after the repository upgrade
succeeds it obtains a fresh installed-foreign inventory, AUR metadata, plan,
provider decisions, and preflight. `moguet --dry-run -Syu --repo` shows only
the repository intent and does not query AUR or source-build preferences.

`plan` and `deps` normally show a compact result with attention before routine
inventory. `deps` retains nonempty dependency lists; empty categories and a
PackageBase identical to the package name are omitted. Successful constraints
are counted together, while unsatisfied, unknown, and invalid results remain
visible. Use `moguet --details plan <pkg>` or `moguet --details deps <pkg>` for
full state/readiness, provenance, relation diagnostics, all constraint reasons,
and the existing empty-category inventory. Both modes use the same typed result
and preserve provider choices, readiness, and exit status. See the
[plan/deps presentation policy](https://github.com/seekerkrt/moguet/blob/develop/docs/compatibility.md#compat-plan-deps-presentation).

Human-readable diagnostics are projections of typed state, never the authority
used to classify it. English and Japanese keep the same hierarchy: a normal
summary first, attention-required details next, and route-owned necessary
detail last. Operation outcome and package-state observation remain distinct;
plan construction, completeness, and execution readiness are reported
independently. A successful but unverified observation remains successful with
the required check, `Unknown` is not rewritten as `NoOp`, and severity,
blocking, and exit-status effect remain separate dimensions.

`-Qua` checks installed foreign packages against the AUR using the default database.
Saved source-build preferences do not affect this query. Normal output omits packages
without an update unless they need attention. There is no up-to-date count or list of
skip reasons. `--details` adds the number and name of each package at display time.
With `--devel`, a changed Git revision gets its own update line. A matching revision
adds no update line. Missing evidence may require a manual check.

Warnings about absent AUR packages, unavailable version comparisons, required checks
or unsupported tracking can accompany status 0. A failed batch or Git observation
can leave other updates visible with status 1. An invalid RPC response can stop
the query before any package results appear.

`-Qua`, exact target-less `-Syu` / `-Su` (including `--repo`), `upgrade-aur`,
`upgrade-all`, and `--dry-run -S <pkg>` also accept `--details`. For updates and dry runs, normal output
aggregates up-to-date AUR targets and keeps update candidates, non-AUR foreign
packages, required checks, blockers and partial outcomes visible. Detailed output
retains per-target skips and the full dry-run route, phase, dependency authority,
build, artifact and transaction information. Display density does not change
routing, readiness, execution, confirmation or exit status. The existing remote
build and `-S --select` detail option also applies to their dry-run output. Other
dry-run routes keep their existing presentation.

**Choosing an upgrade command:** Use exact target-less `moguet -Syu` for the
ordinary AUR-helper update: it completes the official repository system
upgrade, then re-evaluates the installed foreign/AUR state and performs a
normal AUR update. It neither enumerates nor reads saved source-build
preferences, including a PackageBase fallback preference, and preference data
is not applied to the AUR work environment. A valid, invalid, unreadable, or
otherwise failing saved preference therefore does not affect this route.

The explicit `upgrade*` commands are Moguet source-aware workflows and keep
strict saved-preference handling. `upgrade` performs the repository system
update plus configured source-build preferences. `upgrade-aur` updates only
installed AUR packages (it does not run the repository system update), while
still checking and applying saved source-build preferences for those AUR
targets. `upgrade-all` performs the repository update, configured-source
lifecycle, and remaining AUR update. These commands are not aliases for
ordinary `-Syu`.

Only the exact target-less `-Syu` and `-Su` tokens enter the combined route.
`-Su` uses the current sync databases without adding a refresh; it shares the
repository-first, fresh-AUR, dry-run, source-selection, and safety contracts of `-Syu`.
`-Sy`, `-Syy`, alternate or separated modifier spellings, target-bearing
`-Syu <pkg>` / `-Su <pkg>`, and unknown modifier forms retain their existing routing and do
not start an installed-AUR sweep. Initially, `--needed` is the only pacman
semantic option supported by automatic combined `-Syu`; it applies only to
the repository transaction. Any other pacman semantic option or unsupported
argument form fails before repository mutation, with guidance to use
`moguet -Syu --repo` or `moguet -Su --repo`. The repository-only form removes the semantic selector
before invoking pacman, preserves the compatible pacman pass-through surface,
and performs no AUR inventory, AUR RPC, preference, cache, Git, or makepkg
work. `moguet -Syu --aur` and `moguet -Su --aur` are unsupported; use the source-aware
`moguet upgrade-aur` for an AUR-only update. `--noconfirm` never bypasses
provider, conflict/replacement, required `RequiresCheck`, or other safety
guards, and it never approves an unverified devel update.

In v2.12.0, VCS/devel Git revision tracking is **OFF by default**. Ordinary AUR
updates compare the installed full package version with AUR RPC Version,
including VCS packages; OFF does not exclude them from normal version updates.
Use `--devel` when Git revision assessment is also needed, or set
`[updates] devel = true` in user configuration for persistent opt-in.
`--no-devel` temporarily disables that configured opt-in. Explicit CLI policy
overrides user configuration, which overrides the built-in OFF default.

```sh
moguet -Syu
moguet -Syu --devel
moguet -Syu --no-devel
moguet -Su --devel
moguet -Qua --devel
moguet upgrade-aur --devel
moguet upgrade-all --devel
```

Both options take no value. Repeating the same option is allowed; combining
`--devel` and `--no-devel` is a usage error (exit 1), with no last-one-wins rule.
They are supported only on exact target-less Auto `-Syu` / `-Su`, exact
target-less `-Qua`, and `upgrade`, `upgrade-aur`, `upgrade-all`. The five update
routes also support them with `--dry-run`; `-Qua --dry-run` is unsupported.
The supported `-Qua` form has no pacman tail or `--` marker; existing Moguet
`--details` and `--noconfirm` remain accepted.
The query uses the default database. Targets, database or configuration overrides,
extra modifiers and the end-of-options marker fail with status 1 before database
access or RPC. Bare `-Qau` checks versions only, even with tracking enabled.
Separate forms such as `-Qu -a` still go to pacman.
Explicit options, including OFF, reject `--repo` / `--aur`, target-bearing
forms, `-Qau` and delegated pacman forms, `build`, inspection and source
maintenance routes before mutation. Help/version reject an actual option
occurrence before reading config or initializing XDG/logging. A token consumed
as a pacman option value or after `--` remains a value/operand, rather than
acquiring Moguet policy semantics. Config opt-in adds no tracking to routes
outside this scope.

Version-only output means that Git remote revision was **not observed**, not
that Git is up to date. Suffix evidence remains a hint, not proof of Git source
or revision equality. `--devel` requests assessment; it grants no source review,
bootstrap, build or install approval, and `--noconfirm` does not approve initial
tracking bootstrap. OFF retains source review, build proof, install safety and
eligible provenance publication for normal version updates.

Historically, Moguet v2.5.0 treated installed exact-AUR packages with conventional `-git`,
`-svn`, `-hg`, `-bzr`, `-cvs`, or `-darcs` suffix evidence as devel
candidates. When the normal AUR version was not newer and only that suffix
evidence was available, `moguet -Qua` reported `RequiresCheck` with the package,
PackageBase/child evidence, and reason instead of silently treating the
package as up to date. A normal newer AUR version remained an update candidate
and kept the existing precedence.

With tracking enabled, `-Qua` check notices and registered source rebuild prompts identify the PackageBase, the child package, and the reason for review.

With tracking enabled, `RequiresCheck` is neither `UpToDate` nor an automatic
rebuild decision. In ordinary exact target-less `-Syu` / `-Su`, an independent target in this state is
skipped with a non-blocking warning; unrelated normal AUR updates can continue,
and the aggregate can succeed. Its update status remains unverified. If another
update candidate requires that target through a dependency, provider, or
required-child relation, the affected root remains blocked and the operation
is non-zero. `upgrade-aur`, its dry-run, and the fresh AUR phase of
`upgrade-all` retain their strict whole-operation blocker behavior. Non-TTY use
and `--noconfirm` do not add a prompt or approve a rebuild.

For an independent target whose initial provenance observation is genuinely
missing, tracking-enabled interactive exact target-less `-Syu` / `-Su` can offer an explicit tracking
bootstrap with a default-No confirmation. Before offering it, Moguet observes
an exact AUR recipe without changing cache or state and checks the trial source
shape. The trial supports a declared PackageBase child set and one floating HTTPS Git source, plus
bounded local patch/config inputs at the recipe root without renaming. Multiple
declared architectures are supported; architecture-qualified sources remain
unsupported. Tracked regular-file identity and exact bytes are proved by full
review and the isolated build stages. Unavailable or unsupported observations
keep the existing warning/skip behavior. This trial is not build or provenance proof.

Bootstrap decisions precede cache, provider, and dependency mutations for those
targets. After explicit migration acceptance, Moguet acquires the exact observed
recipe in a fresh private workspace. The old recipe cache is neither read as
authority nor changed, regardless of its cleanliness, HEAD, origin, or leftover
files. Acquisition failure stops without falling back to that cache. A separate
explicit full-review acceptance is required, including when a prior review
exists, followed by the existing supported build, exact install, fresh
installed binding, and successful provenance publication. A separate explicit
acceptance selects the exact upstream snapshot (remote, selector, root/tree,
file identities and submodule pins) as build input. It does not certify
source-code safety or require reading every upstream blob; binary and large
assets do not alone make the snapshot unsupported. Recipe-local inputs retain
full content review. Normal output summarizes closure size, root tag count, and
submodule count; `--details` shows the complete root tag mapping, per-file
identity, and exact submodule pins. `--noedit` is allowed;
`--nodiff`, `review.diff = "skip"`, `--noconfirm`, and non-TTY input do not approve
bootstrap. Decline skips the target; cancellation or a later execution failure
stops subsequent work without rollback. Invalid, corrupt, future, mismatched,
and unsafe state are never repaired this way. This bootstrap does not change
`upgrade-aur`, `upgrade-all`, query/dry-run behavior, or explicit target routing.

Historically, v2.5.0 did not query or compare the upstream VCS revision or publish
devel build provenance. Moguet now includes the trusted
HTTPS Git remote revision observer foundation from
[issue #475](https://github.com/seekerkrt/moguet/issues/475), limited to
default HEAD and exact branches with strict complete SHA-1 / SHA-256 results.
The internal [issue #476](https://github.com/seekerkrt/moguet/issues/476)
Slice 7-B coordinator compares the provenance tip with fresh installed and
reviewed state before querying the remote, then rechecks local state before
returning `UpdateAvailable` / `UpToDate`. Slice 7-D connects this producer to
tracking-enabled normal AUR updates, registered AUR updates, `-Qua`, and affected dry-run routes.
A newer normal AUR version keeps precedence without a Git query; same/older
versions may be refined by the validated Git assessment. Git revision differences
are displayed separately from package-version changes.

The initial authoritative execution path requires a real reviewed pin and the
supported HTTPS Git subset. Ordinary updates build a split PackageBase once,
install only selected children, and keep one v1 provenance record per selected
installed child. Unrequested siblings are never installed automatically.
It consumes S4/S5/S6 once, with no legacy
fallback after starting. Installation success and provenance publication failure
remain separate partial outcomes and produce a non-zero result. Registered
`RequiresCheck` uses an explicit default-No rebuild confirmation; this does not
replace source review. `--noconfirm` cannot supply review authority. See the
[normal devel route contract](https://github.com/seekerkrt/moguet/blob/develop/docs/contracts/devel-normal-routes.md).
For automatic Version updates through exact target-less Auto `-Syu` / `-Su`,
a supported split PackageBase with one selected child and one floating HTTPS
Git source also uses this reviewed build path. It validates dynamic `pkgver()`
outputs after source preparation, checks all produced children, and installs
only the selected child. Exact recipe acceptance and separate explicit source
snapshot approval are required; `--devel` and `--noconfirm` do not supply them.
This subset does not extend upgrade-family, registered or explicit builds,
multiple Git sources, multiple selected children, or unsupported build/install
intents. Other Legacy dynamic recipes retain their existing limitations.
The provenance format remains schema v1 in a separate XDG state namespace.
Unknown/future schemas and corrupt or unsafe history fail closed; the updater does
not repair records, adopt external history, or automatically create a missing baseline. A baseline
requires an explicitly reviewed supported build, an actual install, and successful
publication. Same-version reinstalls invalidate historical provenance when the
installed artifact binding changes. See the [devel tracking and migration contract](https://github.com/seekerkrt/moguet/blob/develop/docs/contracts/devel-tracking.md).

Automatic AUR updates selected on a **Version** basis also check the actual
built artifact before installation. For each selected child, its full version
must be newer than the fresh installed version **and** at least the observed
AUR RPC Version. Arch/libalpm comparison includes epoch and pkgrel; exact RPC
equality is not required, so a newer dynamic version can pass. Same-version or
older artifacts, versions below RPC, changed/disappeared installed children,
failed installed observations, invalid version evidence, unavailable comparison
authority and mismatched child,
PackageBase or source identity stop with an `AutomaticAurVersionGuardFailure`
diagnostic and a non-zero result before that install transaction. Completed
earlier work remains reported; the affected install is not reported as success.
Moguet does not automatically rebuild, retry or roll back. This guard does not
apply indiscriminately to GitRevision updates, initial tracking bootstrap,
explicit builds, registered custom-baseline rebuilds, dependencies or unselected
split siblings. The check and subsequent pacman transaction are not fully
atomic. Registered AUR `OnlyIfUpdated` retains its `.SRCINFO` and pre/post-system
baseline rules when tracking is OFF.

`--aur` limits supported `-S`, `-Ss`, and `-Si` forms to AUR. `--repo`
limits those forms to official binary repositories and is also the
repository-only selector for exact target-less `-Syu` / `-Su`. `--aur` is not accepted
with either form. Combining the selectors is an error before an external command or
AUR query. Pacman-only routes preserve compatible pacman options; a
source-build route rejects options whose meaning cannot be preserved instead
of silently ignoring them.

`-S --select [--needed] <query>` is the interactive source-aware discovery form. Without
a source selector it searches both official repositories and AUR; `--aur` or
`--repo` limits the candidate source. Only `--needed` has a shared meaning on
both selected routes. Non-TTY use and `--noconfirm` fail without querying or
choosing a package.

Source-build preferences are managed with multi-target `add-src`, `edit-src`,
`del-src`, and `revert`, plus target-less `list-src`. A one-off
`build <pkg> [V=K...]` resolves a remote package and uses only invocation-local
assignments. `build <pkg> --use-preference` reads the saved source-build
preference for that package. It fails before building if none is registered or
if any `V=K` assignment (including an empty value) is also supplied. Saved
empty values retain their existing omit behavior; invocation-local empty
values are forwarded.

`build <pkg> V=K... --save-preference` promotes only those explicit ordered
assignments after the complete build/install lifecycle succeeds. It requires
at least one assignment and rejects `--use-preference`, `--dry-run` and local
builds. An existing preference stops the build; use `edit-src <pkg>` to change
it. A preference created by another process during the build is also preserved,
and promotion fails. Optional `--rmdeps` cleanup failure after build/install
success does not prevent saving, but still returns failure. Plain builds and
`--noconfirm` never imply saving. PKGBUILD / `.install` edit persistence keeps its
separate patch-customization consent.

Saving is limited to values that round-trip exactly through the existing
preference parser and format, including the complete assignment order and
duplicate keys. Values that would change through variable expansion, comments
or line splitting fail before building; literal `$HOME` or embedded newlines
are examples. Plain one-off builds keep their existing value contract.

### Reviewed AUR source workflow

For an AUR Git source build, Moguet keeps the last accepted exact
upstream commit for each PackageBase in persistent XDG state. After fetch or
clone, it pins one exact target commit. With no reviewed state—including an
existing cache created before this workflow—the first affected PackageBase
gets a full tracked-file review. A later target is reviewed from the previous
reviewed revision; an ordinary build reuses the same target without a new prompt or state write. The explicit devel
tracking bootstrap described above always requires a full review, including the same target. If the
old commit object is unavailable, Moguet presents a full rebaseline review
instead of falling back to the cache checkout. Invalid, corrupted, or
source-mismatched state requires an explicit full rebind review; future or
unsafe state fails closed.

The review inventory covers every tracked added, modified, deleted, renamed,
or type-changed file, not an extension allowlist. Root `PKGBUILD` and top-level
`*.install` files receive review-sensitive guidance, while patches, service
units, helper scripts, local source/config files, binary changes, and other
tracked content remain visible. `.SRCINFO` stays visible as lower-priority
generated metadata and is not a substitute for source review.

By default, only an explicit interactive `y` or `yes` after a complete review advances the stored revision.
With `--auto-accept-upstream`, an ordinary forward update from a valid baseline to a different exact
AUR recipe commit can advance it without reading an answer. Moguet displays the entire review,
flushes it, then prints and flushes a notice identifying the policy and revision. The acceptance is
recorded as `policy_cli` or `policy_config`. Initial/full review, divergent history, rebaseline/rebind,
and all authoritative devel builds require manual acceptance. When a manual-only route encounters
a policy-accepted record at the same target, it shows the full review again. Provider and root
selection, editing, build mode, patch and metadata decisions, upstream application snapshots,
submodule closure, install and removal keep their own confirmations.

Eligible commands are remote `build`, supported targeted `-S` installs (Auto, `--aur`, or `--select`),
`upgrade` for registered AUR sources, `upgrade-aur`, `upgrade-all`, and exact target-less Auto `-Su` /
`-Syu`. An AUR root and each canonical AUR dependency produced by the existing source plan need their own eligible review, including
on supported cleanup routes. An official root alone does not start AUR dependency resolution. Mixed plans apply the policy only to eligible AUR work. A standalone
remote build or targeted install that resolves entirely to official packages rejects either explicit
flag before the first package transaction. A composite upgrade with no eligible work can still
succeed. Both flags are usage errors on `build --local` (including its AUR dependencies), `--repo`,
inspection, plan, deps, fetch, dry-run, information-only queries such as `-Qua`, delegated pacman
operations, help/version, and unsupported forms. A configured opt-in alone leaves those routes usable.

On a supported invocation, an enabled policy requires interactive stdin, diff display and normal
confirmation. Non-TTY stdin, `--noconfirm` or effective diff skip exits 1 before logging, cloning or
a package transaction, including the first phase of a composite upgrade. Use `--diff` to override a
configured skip, or disable the policy for the invocation. With the policy off, `--nodiff`, a review decline, `--noconfirm`, or non-TTY input may retain the
existing compatibility build behavior, but they do not advance reviewed
state. Cancellation, EOF, input failure, an unsupported review, and unsafe or
future state stop without advancing it.

At an ordinary manual AUR recipe prompt, n leaves the review record unchanged.
The build and installation may still proceed, even on the first review with automatic
acceptance enabled. Enter q, quit or cancel to stop. Interactive EOF also cancels.
Completed work, including a repository upgrade, is retained.

At the initial Git tracking prompt [y/N], n skips setup for that PackageBase.
Independent updates can continue. An ordinary update sharing that base remains
unattempted and the command exits nonzero. After you agree to start, n at the
required full review [y/n] stops the build and subsequent work.

An accepted build is checked out at the exact target commit; mutable checkout
HEAD, branches, and remote refs are not build authority. Publication uses a
compare-and-swap guard so a concurrent review is not overwritten, and a later
build or install failure does not roll back a correctly accepted revision.
`--edit` / `--noedit` control invocation-local PKGBUILD and `.install` editing,
not upstream acceptance: editor changes are a separate overlay on the reviewed
commit. Official-repository and `build --local` routes do not create this
state. See the [reviewed AUR source state contract](https://github.com/seekerkrt/moguet/blob/develop/docs/contracts/reviewed-source-state.md).

### Per-package build customization

The existing v2.x `[V=K...]` and source-build preference forms let you adjust
one package's build environment without editing the system-wide
`/etc/makepkg.conf`. Complete replacement and inheriting the system values
before a local modification are separate patterns; choose between them for the
specific task rather than treating either one as a universal default.

For a one-off complete override:

```bash
moguet build example-package \
  CFLAGS="-O3 -pipe" \
  CXXFLAGS="-O3 -pipe"
```

Each named variable is set to an explicit value for this package build; it is
not merged with the corresponding system-wide value. This can be useful when
deliberately simplifying flags for troubleshooting or trying a package-specific
setting. `-O3` is illustrative here, not a performance recommendation.

To inherit the current system settings and modify only one part:

```bash
source /etc/makepkg.conf

moguet build obs-studio \
  CFLAGS="${CFLAGS/-O2/-O3}" \
  CXXFLAGS="${CXXFLAGS/-O2/-O3}"
```

Here, `source` loads `/etc/makepkg.conf` into the current shell as a baseline;
it does not modify the file. Each substitution preserves the other existing
flags and changes a matching `-O2`; if that text is absent, the value remains
unchanged. This is not a universal optimization recipe, and `-O3` remains an
illustrative value.

A mixed C/C++ package may need both `CFLAGS` and `CXXFLAGS`, while a C-only or
C++-only package may need different variables. The package's `PKGBUILD` and
upstream build system determine which environment flags they consume; Moguet
does not guarantee that these variables affect the compiler invocation.

Plain `build` remains a one-off operation. To save the settings used by a
successful remote build/install, add `--save-preference` to that invocation.
You can also register settings directly with `add-src`. Save a complete override with:

```bash
moguet add-src example-package \
  CFLAGS="-O3 -pipe" \
  CXXFLAGS="-O3 -pipe"
```

Each assignment is appended in order to every package already listed in the same
command. Adding another package keeps earlier packages in scope. Earlier assignments
are not copied to the new package. For example:

```sh
moguet add-src target-a KEY1=value1 target-b KEY2=value2
```

This appends `KEY1=value1` and `KEY2=value2` to target-a, and only `KEY2=value2` to
target-b. Use separate commands for independent settings. Quote references such as
`'REF=$KEY1'` to prevent expansion by your shell. When Moguet reads the file, it
uses the latest preceding definition in that file. Undefined references expand to
empty strings. Empty values are saved but omitted from the saved build arguments.
Earlier writes may remain if a later assignment fails.

Or save the result of inheriting and locally modifying the system values:

```bash
source /etc/makepkg.conf

moguet add-src obs-studio \
  CFLAGS="${CFLAGS/-O2/-O3}" \
  CXXFLAGS="${CXXFLAGS/-O2/-O3}"
```

`build --local [--use-patches] <directory> [V=K...]`
instead treats exactly one user-owned directory as a local PackageBase source;
it does not infer a local root from a path-like package operand or query AUR for
that root.

The local route reads a safe `.SRCINFO` without modifying it. Missing, invalid,
or known-stale metadata requires PKGBUILD review and explicit no-default consent
before `makepkg --printsrcinfo`; non-TTY input and `--noconfirm` stop instead of
authorizing evaluation. Moguet builds from an invocation-owned source snapshot,
leaves the user-owned tree unchanged, and installs every valid unique `pkgname`
child declared by the accepted metadata as an explicit root. Dependency
artifacts retain dependency install reasons, and an already explicit installed
package is never demoted.

Installed Bash, Zsh and Fish completions add literal local sync package-name
prefixes for the first operand of plain `moguet -S`, for example
`moguet -S ch<Tab>`. This reads the existing default sync database without
refreshing it. Additional options or operands, search (`-Ss`), `--select`,
`--aur`, alternate database/root options and `--` suppress this provider.
If it is unavailable or fails, ordinary static option completion remains.
Finite attached values for `--build-mode=` are completed from the public CLI
authority, respecting compatible aliases. Broader runtime-aware completion
remains future work.

In the delegated `-Q` context, completions also project upstream pacman option
tokens from a version-identified raw query-help snapshot. They do not run help
at Tab time or infer option semantics from it. Completion stops after `--`, a
pending value or a tail whose arity is unknown. This is a narrow token projection,
not a claim of full pacman compatibility.

Zsh groups option candidates by CLI ownership; Fish shows that category in
descriptions. Bash keeps raw option tokens. These labels do not change the
available candidates or the inserted command arguments.

### Local recipe patches

Patch customization is **Experimental**; its CLI, record schema and presentation may
change during dogfooding. Safety and failure semantics remain strict.

`moguet list-patch` discovers saved associations without selecting or applying them.
Normal output shows one row per association: PackageBase, source kind and canonical
source location, patch count, and material root. Rows sort by PackageBase, source kind (local then AUR), then source
location (bytewise); patch order within each saved series is preserved.
`moguet list-patch --details` also shows the record schema version, ordered patch
filenames and **saved expected** SHA-256 digests. Neither form opens or checks external
source/material paths, reads patch bytes, or recomputes material digests. Missing or
changed material does not prevent listing; listing does not certify material health.
Malformed, unsupported, unsafe or mismatched registry records stop the command with
an error instead of being skipped. A missing/empty registry is reported without
creating it. Local v1 and AUR v2 associations can coexist. AUR records identify the
canonical AUR Git URL and resolved PackageBase; listing never contacts that remote.
AUR registration/update use internal APIs. Ordinary reviewed AUR edits can now create
an association through the explicit save flow below. The existing patch commands still register local sources.

After editing root `PKGBUILD` or an existing top-level `*.install` and accepting `Proceed with build?`, a normal reviewed ordinary
AUR build asks `Save this edit as patch customization? [y/N]`. No or an empty answer
continues with the accepted edit without generating, publishing or registering a patch.
`--noconfirm` and non-TTY input use safe No; piped `yes` is not save permission.
Yes asks for a patch directory with no default. Choose an existing directory you own,
outside the cache, source checkout and registry. Absolute paths are accepted; relative
paths resolve from the command's starting directory. This input does not pass through
a shell: `~`, `~user` and environment variables such as `$HOME` are not expanded.
Moguet does not create the destination. Symlinks, unsafe permissions and traversal paths are rejected.

Yes generates one strict Git patch per changed supported file and verifies that the ordered
series exactly reproduces the accepted recipe state. Existing top-level `*.install` files
are supported for content edits; add, delete, rename, type and mode changes are not.
Other source payload and nested files are not saved. A separate explicit
`makepkg --printsrcinfo` consent confirms the accepted source identity in an owned copy;
the current manual-edit dependency plan is unchanged. Moguet publishes a deterministic
`PKGBUILD-<SHA-256>.patch` or `INSTALL-<SHA-256-of-path>-<SHA-256-of-patch>.patch`
per changed file without overwriting, then registers the complete ordered series and
**generated expected digests**. Existing PKGBUILD-only associations remain readable and applicable.
Existing associations are rejected; save never appends, updates or replaces them.
Only complete success continues the current build with the same accepted edit.
Any save failure stops with a nonzero result. After publication, a registration failure
leaves the user material in place and reports the incomplete or uncertain registry outcome.
Cancellation, EOF and input failure stop the operation separately from No.

This creation flow is Experimental and excludes compatibility, official/local source,
Auto `-S`, targetless and dry-run routes. Authoritative devel plus Save Yes is unsupported
and stops; edited `.SRCINFO` cannot downgrade that decision. Save No preserves existing
manual-edit behavior. Save consent is separate from future Apply consent and does not
save source payloads or source-build `V=K` preferences.

`upgrade`, `upgrade-aur`, and `upgrade-all` discover saved AUR associations after exact
source resolution and ask `Apply saved patch customization to this update of <PackageBase>? [y/N]` for each PackageBase.
No, an empty answer, non-TTY input, and `--noconfirm` use the stock path without opening
or hashing patch material. The association remains unchanged. Registry corruption is
an error, not absence. Yes acquires and verifies the complete series, applies it to a
fresh current-upstream candidate, checks every supported recipe file after ordered replay,
and uses fresh metadata for the combined dependency
plan. Upstream review and explicit pre/postpatch metadata-evaluation consent remain
separate. Additional editor changes are not combined with the selected series.
Any selected customization failure stops; there is no stock/Legacy fallback or repair.

Custom recipe preparation can clone, review and evaluate before the final dependency
plan, including before the system phase of `upgrade`. Package transactions retain their
existing order; later failure does not roll back an earlier transaction. Required children outside the fresh child set or a changed build
environment invalidate the prepared candidate. Dry-run observes only the
stock plan and neither selects nor evaluates patches. Exact target-less `-Su` / `-Syu`,
Auto `-S`, plain remote build and plain local build do not discover saved patches.

Saved patches with **authoritative devel execution are unsupported**. Yes stops for
both forced GitRevision/bootstrap intent and ordinary version updates whose unmodified
current recipe and install policy select authoritative execution. Adding an overlay
never silently downgrades that route to Legacy. No preserves the stock devel route.
Customization-aware devel proof/provenance is a separate follow-up.

Use `moguet add-patch <directory> <patch-directory> <patch-file>...` to associate
an ordered series of Git unified text patches with a local source's canonical
path and PackageBase. Patch files are distinct leaf names in the selected directory;
the directory can be absolute or relative without `..`. The initial consumer only
modifies an existing regular `PKGBUILD`, using strip level 1. Material remains
user-owned. Moguet stores references, order and SHA-256 digests in
`${XDG_CONFIG_HOME:-$HOME/.config}/moguet/patches.d/`.

Explicitly select the series with
`moguet build --local --use-patches <directory> [V=K...]`.
Plain local builds do not read the association store. Registration enables neither
automatic application nor execution consent. Selection is local-only, cannot repeat,
and cannot be combined with `--edit`, `--dry-run` or `--use-preference`.
The original and modified recipe can be displayed for read-only review; `--noedit`
skips these previews. Metadata evaluation requires explicit no-default consent,
including a separate confirmation after patch application. Non-TTY input and
`--noconfirm` do not authorize evaluation. Existing build/install confirmations remain.

All patches are acquired and digest-checked before the same owned bytes are applied
to a fresh invocation-owned candidate. Only fresh postpatch metadata drives the plan
and build; the original source remains unchanged. Reuse after an upstream recipe
update always checks the current candidate. Missing, changed, unsafe or corrupt inputs,
identity changes and apply/build failures stop the selected workflow without a stock
build fallback or automatic repair.

After reviewing edited material, run
`moguet update-patch <directory> <patch-directory> <patch-file>...` to explicitly
replace the order and expected digests. Duplicate registration and absent update/forget
fail. `moguet del-patch <directory> <package-base>` deletes only the association,
even if material is missing; it does not evaluate the recipe or modify material.
Source patch payloads are outside this consumer; their future application belongs to
PKGBUILD's source/checksum/prepare lifecycle and makepkg.
See the [patch customization contract](https://github.com/seekerkrt/moguet/blob/develop/docs/contracts/patch-customization.md).

<!-- parity:configuration -->
## Configuration

Moguet reads one optional, user-owned TOML file:

```text
$XDG_CONFIG_HOME/moguet/config.toml
fallback: ~/.config/moguet/config.toml
```

In a repository checkout, the canonical copy is `sample/config.toml`. A
standard Arch package installation places the same file at
`/usr/share/doc/moguet/examples/config.toml`. Copy it to
`$XDG_CONFIG_HOME/moguet/config.toml`, or to the fallback shown above only when
`XDG_CONFIG_HOME` is unset, before editing it. The enum values `prompt`, `skip`,
`normal`, `rebuild`, and `clean` are TOML strings and must remain quoted; the
canonical sample uses double quotes.

The schema remains version 1; current built-in defaults are:

```toml
schema_version = 1

[review]
pkgbuild = "prompt"
diff = "prompt"
# Accept eligible forward AUR recipe updates after complete interactive display.
# Initial reviews still require a manual answer. At an ordinary recipe prompt,
# n declines recording but may allow installation. Use q to cancel.
# Remove this key entirely before using an older binary, even when false.
auto_accept_upstream = false

[build]
mode = "normal"

# Git revision tracking is opt-in. This is a strict TOML boolean, not a string
# or number. CLI --devel / --no-devel overrides this value for one invocation.
# Older Moguet binaries may reject [updates]; check this manually on downgrade.
[updates]
devel = false
```

Values are composed in this order:

```text
built-in defaults -> user config -> CLI override
```

The canonical CLI overrides are `--edit` / `--noedit`, `--diff` /
`--nodiff`, `--build-mode=normal|rebuild|clean`, `--devel` / `--no-devel`, and
`--auto-accept-upstream` / `--no-auto-accept-upstream`. The latter pair overrides
the `auto_accept_upstream` key in `[review]` for one invocation. This key accepts only TOML
booleans, defaults to false, and is validated even with the negative override. Repeating the same flag is
allowed. Combining the two signs in either order or attaching a value is a usage error. A pacman
option argument or operand after `--` remains data. Moguet consumes both flags before invoking
pacman or makepkg.

Before downgrading, remove the entire `auto_accept_upstream` key from the config. Even `false` is
an unknown key to the old parser. Old readers reject v2 reviewed-source state. Explicit manual recovery
of a damaged tip of unknown version can also write v2 without a policy acceptance. Preserve the
original state and use a compatible binary with it. If an old binary is essential, give only that
invocation a separate, private `XDG_STATE_HOME` and establish its manual baselines from scratch.

`updates.devel` is a strict TOML boolean (`true` / `false`); quoted strings such
as `"true"` and numeric values are rejected. `--rebuild` and
`--cleanbuild` are compatibility aliases for the corresponding build modes.
Conflicting overrides fail before external mutation rather than using
last-one-wins behavior.

For an existing official source checkout, displaying the diff is optional.
If you request it and the display fails, the command stops before reset, build
and installation. The fetch and any earlier system update remain in effect.

`review.diff` and `--diff` / `--nodiff` select the AUR reviewed-source prompt
policy. Skipping that prompt never advances reviewed state. `review.pkgbuild`
and `--edit` / `--noedit` select invocation-local PKGBUILD / `.install` editor
behavior and do not act as upstream review acceptance.

A missing config file is normal. An existing file must contain
`schema_version = 1`; invalid TOML, unknown keys, type errors, invalid enum
values, and unsupported future schema versions stop the invocation. Moguet
does not create, rewrite, or migrate this file automatically, and it does not
use `/etc/moguet` as a system-wide configuration layer.

For migration from v2.11.0 and earlier normal devel tracking, v2.12.0 changes
the default to version-only updates. Add `[updates]` with `devel = true` to
retain the corresponding tracking policy, use `--devel` for one invocation,
or use `--no-devel` to turn configured tracking off for one invocation. Existing
configuration is never rewritten. Older binaries may reject the new `[updates]`
section as unknown configuration; manually check your user config before a
downgrade. This opt-in migration does not delete, repair or migrate provenance
history. The version classification and behavior change are recorded in
[versioning policy](https://github.com/seekerkrt/moguet/blob/develop/docs/versioning.md).

Source-build preferences are separate per-package files under:

```text
${XDG_CONFIG_HOME:-$HOME/.config}/moguet/source-build.d/<package-name>
```

They are not TOML config. `add-src`, `edit-src`, `list-src`, `del-src`,
`revert`, and every source-aware build or explicit `upgrade*` reader use this
one authority. Exact target-less `-Syu`, including its dry-run, deliberately
does not snapshot, enumerate, or read this directory and does not apply a
child- or PackageBase-named fallback preference. A missing store or entry
means no saved preference for strict readers; an invalid name, unsafe entry,
permission error, or I/O failure is a hard error. Read and list operations do
not create directories. An `add-src`, `edit-src`, or successful remote
`build --save-preference` publication that first needs storage creates the
managed directories with mode `0700` and the entry with
mode `0600`. Package install, reinstall, and uninstall do not create,
migrate, or remove either XDG preferences or legacy data.

<!-- parity:xdg -->
## XDG config, source preferences, state, and cache

| Responsibility | XDG path | Fallback |
| --- | --- | --- |
| User configuration | `$XDG_CONFIG_HOME/moguet/` | `~/.config/moguet/` |
| Source-build preferences | `$XDG_CONFIG_HOME/moguet/source-build.d/` | `~/.config/moguet/source-build.d/` |
| Persistent runtime state, reviewed AUR revisions, and log | `$XDG_STATE_HOME/moguet/` | `~/.local/state/moguet/` |
| Reproducible cache | `$XDG_CACHE_HOME/moguet/` | `~/.cache/moguet/` |

If the Moguet cache overlaps its configuration or state directory, or a path includes a symlink, clean stops before running pacman. Use separate XDG directories.

The default log is `moguet.log` in the state directory. Cache contents are not
authoritative and may be regenerated; deleting cache must not delete config or
persistent state. Directories are created only when a command needs them.
Help and version output do not create XDG directories.

Accepted AUR revisions are stored below
`$XDG_STATE_HOME/moguet/reviewed-sources/aur/`, with the HOME fallback below
`~/.local/state/moguet/`. They are PackageBase state, not cache metadata, and
survive cache deletion or recloning. A read-only lookup does not create this
store.

For source-preference access, an unset or empty `XDG_CONFIG_HOME` uses the HOME
fallback. An explicit `XDG_CONFIG_HOME` must be absolute, already exist, and
pass the ownership, type, and permission checks; Moguet creates only the
managed `moguet/source-build.d` children when a write command first needs
them. With the HOME fallback, the same source-preference safety boundary may
create the required config hierarchy. Relative or otherwise unsafe XDG paths
fail closed. When Moguet is run as root, root's own XDG context is used;
Moguet does not infer a different user from `SUDO_USER` or write into that
user's home. This path rule does not make AUR source builds as root acceptable.

<!-- parity:localization -->
## Localization

English text is the source authority and built-in fallback. Japanese is a
formally supported translation. Moguet follows the process locale through
standard GNU gettext behavior (`LC_ALL`, `LC_MESSAGES`, `LANG`, and
`LANGUAGE`) and does not implement `--lang` or a language setting in TOML.

Use `LC_ALL=C` when an English reproduction is useful. If a catalog or entry
is unavailable, the complete English message remains visible. Command and
option tokens, package and repository identities, paths, TOML keys and enum
values, machine-readable fields, and output produced by external programs are
not translated.

English and Japanese man pages use the standard locale-specific layout, so
`man moguet` selects the Japanese page when appropriate and otherwise falls
back to English.

<!-- parity:compatibility -->
## Compatibility and migration

Moguet is pacman-first, not fully pacman-compatible in every source-build
route. Operations handled entirely by pacman pass through options that Moguet
does not consume. When Moguet takes responsibility for an AUR or source-build
route, it preserves only options with an explicitly defined equivalent and
fails before mutation for the rest.

Exact target-less `moguet -Su` now also updates normal installed AUR packages
after repository success. Use `moguet -Su --repo` to retain repository-only
behavior without refreshing sync databases.

Moguet v2.6.0 changes exact target-less `moguet -Syu` from repository-only to
the ordinary AUR-helper behavior: repository system update followed by a
normal installed-AUR update, without reading or applying saved source-build
preferences. Existing users who require the former repository-only behavior
must migrate to `moguet -Syu --repo`. Use `moguet upgrade`,
`moguet upgrade-aur`, or `moguet upgrade-all` when saved source-build
preferences must be checked and applied. The new combined route is sequential,
not atomic; a later AUR failure does not roll back a completed repository
transaction and is reported as partial completion with a non-zero status.

No manual migration is required for an AUR cache created before reviewed-source
state existed. The absence of a record is normal and causes one initial full
review for the first affected PackageBase. Moguet never invents a reviewed
revision from the legacy checkout HEAD, branch, remote ref, or build artifacts.
Invalid, corrupted, source-mismatched, future, or unsafe state is not treated
as missing and remains fail-closed according to the reviewed-source contract.

Moguet does not read `/etc/jpacker/jpacker.conf` as a normal config layer or
use `/etc/jpacker/package.build/` as a source-preference fallback. It does not
automatically copy, merge, rewrite, or delete `/etc/jpacker`. Root-owned legacy
data is not assigned to a user by guesswork. Back up the v1 state and follow
the [English migration guide](docs/migration/v1-to-v2.md) or [Japanese
migration guide](docs/migration/v1-to-v2.ja.md) to recreate understood entries
manually for each target user and to preserve rollback data.

The formal and only packaged v2 command is `moguet`; no `jpacker` binary alias
is supplied. Moguet and jpacker v1.16.0 have disjoint package files and may be
installed together for transition and rollback. Do not run mutating operations
from both helpers concurrently. Their preference stores are not shared. Moguet
ignores and preserves the legacy store; only an explicit per-user migration
changes the XDG authority.

<!-- parity:development -->
## Development

The canonical development repository is
[GitHub](https://github.com/seekerkrt/moguet), with a
[GitLab mirror](https://gitlab.com/seekerkrt/moguet). Questions, suspected
bugs, and feature ideas should start in
[GitHub Discussions](https://github.com/seekerkrt/moguet/discussions).
[GitHub Issues](https://github.com/seekerkrt/moguet/issues) track concrete work
managed by the maintainer; a reproducible bug with sufficient observation
details may be submitted directly through the
[Bug Issue Form](https://github.com/seekerkrt/moguet/issues/new?template=bug-report.yml).
Pull requests are managed on GitHub.

See
[CONTRIBUTING.md](https://github.com/seekerkrt/moguet/blob/develop/CONTRIBUTING.md)
before proposing a change. Do not post security-sensitive details in public
Discussions or Issues; follow
[SECURITY.md](https://github.com/seekerkrt/moguet/blob/develop/SECURITY.md) and
[report them privately](https://github.com/seekerkrt/moguet/security/advisories/new).

The active integration branch is `develop`; stable releases are on `main`.
See
[docs/development.md](https://github.com/seekerkrt/moguet/blob/develop/docs/development.md),
and
[docs/versioning.md](https://github.com/seekerkrt/moguet/blob/develop/docs/versioning.md).
Release planning is tracked in [GitHub milestones](https://github.com/seekerkrt/moguet/milestones);
planned scope does not establish publication status.
Current capability is described by the `develop` implementation, public help/man,
and [current contracts](https://github.com/seekerkrt/moguet/blob/develop/docs/contracts/README.md).
The closed [customization/release roadmap #344](https://github.com/seekerkrt/moguet/issues/344)
is historical context, not the current status authority.

<!-- parity:license -->
## License

Moguet releases and jpacker v1.15.0 through v1.16.0 are distributed under `GPL-3.0-or-later`.
jpacker v1.14.0 and earlier releases were distributed under the MIT License.
Those historical releases remain
available under their original license; their tags, releases, and granted
permissions are unchanged by the Moguet rename.

- GNU GPL version 3 full text: [LICENSE](https://github.com/seekerkrt/moguet/blob/develop/LICENSE)
- Version boundary and distribution policy: [docs/LICENSING.md](docs/LICENSING.md)
- Linked/compiled components and external programs: [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)
- Historical MIT text for v1.14.0 and earlier: [LICENSES/jpacker-MIT-legacy.txt](https://github.com/seekerkrt/moguet/blob/develop/LICENSES/jpacker-MIT-legacy.txt)

Moguet directly and dynamically links libalpm and libcurl and compiles the
system nlohmann-json and toml++ headers into its binary. pacman, pacman-conf,
makepkg, git, vercmp, and the other programs listed in the notices remain
separate programs invoked across a process boundary.
