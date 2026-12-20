#!/bin/sh
set -eu

# Assertions target the canonical untranslated CLI output.
# Do not inherit locale settings from the invoking environment.
LANG=C
LC_ALL=C
export LANG LC_ALL
unset LANGUAGE

test_binary=$1
repo_root=$(CDPATH= cd "$(dirname "$0")/.." && pwd)
. "$repo_root/scripts/validation-status.sh"
MOGUET_TEST_REPOSITORY_ROOT=$repo_root
export MOGUET_TEST_REPOSITORY_ROOT
. "$repo_root/tests/test-command-safety.sh"
tmp_dir=$(mktemp -d)

cleanup() {
    rm -rf "$tmp_dir"
}
trap cleanup EXIT INT TERM

if ! command -v script >/dev/null 2>&1; then
    echo "script(1) is required for command inspection tests" >&2
    exit 1
fi

export PATH=$repo_root/tests/stubs:/usr/bin:/bin
require_exact_test_command pacman-conf "$repo_root/tests/stubs/pacman-conf"
require_exact_test_command makepkg "$repo_root/tests/stubs/makepkg"
require_exact_test_command pacman "$repo_root/tests/stubs/pacman"
require_exact_test_command sudo "$repo_root/tests/stubs/sudo"
require_exact_test_command git "$repo_root/tests/stubs/git"
require_exact_test_command vercmp "$repo_root/tests/stubs/vercmp"

setup_case() {
    case_name=$1
    case_dir=$tmp_dir/cases/$case_name
    stdout_file=$case_dir/stdout
    stderr_file=$case_dir/stderr
    command_log=$case_dir/commands.log
    repository_metadata_state=$case_dir/repository-metadata.state
    provider_installed_state=$case_dir/provider-installed-state

    mkdir -p \
        "$case_dir/home" "$case_dir/xdg-config" \
        "$case_dir/xdg-state" "$case_dir/xdg-cache"
    chmod 0700 "$case_dir/xdg-config"
    : > "$command_log"
    : > "$repository_metadata_state"
    : > "$provider_installed_state"
    export HOME=$case_dir/home
    export XDG_CONFIG_HOME=$case_dir/xdg-config
    export XDG_STATE_HOME=$case_dir/xdg-state
    export XDG_CACHE_HOME=$case_dir/xdg-cache
    export MOGUET_TEST_COMMAND_LOG=$command_log
    export MOGUET_TEST_PACKAGE_METADATA_EVENT_LOG=$command_log
    export MOGUET_TEST_PACKAGE_METADATA_STATE_FILE=$provider_installed_state
    export MOGUET_TEST_REPOSITORY_METADATA_STATE_FILE=$repository_metadata_state
    MOGUET_TEST_PACMAN_CONF_REPOSITORY_LIST='core
extra'
    export MOGUET_TEST_PACMAN_CONF_REPOSITORY_LIST
    export MOGUET_TEST_PACMAN_EXIT_CODE=1
    export MOGUET_TEST_SUDO_EXIT_CODE=99
    unset MOGUET_TEST_INSPECTION_FOREIGN_VERSION MOGUET_TEST_ALPM_VERCMP_LOG
    unset MOGUET_TEST_INSPECTION_SCENARIO
    unset MOGUET_TEST_INSPECTION_REPOSITORY_FAILURE_PACKAGES
    unset MOGUET_TEST_PACMAN_INSTALLED_PACKAGES
    unset MOGUET_TEST_PACMAN_QM_OUTPUT
    unset MOGUET_TEST_PACMAN_Q_OUTPUT
    unset MOGUET_TEST_PACMAN_Q_EXIT_CODE
    unset MOGUET_TEST_PACMAN_REPO_PACKAGES
    unset MOGUET_TEST_GIT_REMOTE_URL
    unset MOGUET_TEST_GIT_CLONE_EXIT_CODE
    unset MOGUET_TEST_GIT_CLONE_FAIL_DESTINATION
    unset MOGUET_TEST_GIT_CLONE_FAIL_DESTINATION_EXIT_CODE
    unset MOGUET_TEST_GIT_CLONE_SYMLINK_TARGET
    unset MOGUET_TEST_GIT_CLONE_FIXTURE_DIR
    unset MOGUET_TEST_MAKEPKG_EXIT_CODE
    unset MOGUET_TEST_PACKAGE_METADATA_INITIALIZE_FAILURE
    unset MOGUET_TEST_PACKAGE_METADATA_INITIALIZE_FAILURE_AT
    unset MOGUET_TEST_PACKAGE_METADATA_QUERY_FAILURE_PACKAGE
    unset MOGUET_TEST_PACKAGE_METADATA_QUERY_FAILURE_AT
    unset MOGUET_TEST_FOREIGN_PACKAGE_INVENTORY_STATE_FILE
    unset MOGUET_TEST_PACKAGE_METADATA_PACMAN_CONF_EXIT_CODE
    unset MOGUET_TEST_PACKAGE_METADATA_PACMAN_CONF_FAILURE_AT
    unset MOGUET_TEST_PACMAN_CONF_REPOSITORY_LIST_EXIT_CODE
    unset MOGUET_TEST_ALPM_VERCMP_EXPECTED_LHS
    unset MOGUET_TEST_ALPM_VERCMP_EXPECTED_RHS
    unset MOGUET_TEST_ALPM_VERCMP_RESULT
    unset MOGUET_TEST_ALPM_VERCMP_EXPECTED_LHS_2 MOGUET_TEST_ALPM_VERCMP_EXPECTED_RHS_2 MOGUET_TEST_ALPM_VERCMP_RESULT_2
}

expect_constrained_provider_version_match() {
    export MOGUET_TEST_ALPM_VERCMP_EXPECTED_LHS=2
    export MOGUET_TEST_ALPM_VERCMP_EXPECTED_RHS=1
    export MOGUET_TEST_ALPM_VERCMP_RESULT=1
}

show_case_diagnostics() {
    echo "--- stdout ---" >&2
    sed -n '1,260p' "$stdout_file" >&2
    echo "--- stderr ---" >&2
    sed -n '1,260p' "$stderr_file" >&2
    echo "--- command log ---" >&2
    sed -n '1,320p' "$command_log" >&2
}

fail_case() {
    echo "$1" >&2
    show_case_diagnostics
    exit 1
}

run_ok() {
    : > "$command_log"
    if ! "$test_binary" "$@" </dev/null > "$stdout_file" 2> "$stderr_file"; then
        fail_case "expected command to succeed: $*"
    fi
}

run_fail() {
    : > "$command_log"
    set +e
    "$test_binary" "$@" </dev/null > "$stdout_file" 2> "$stderr_file"
    exit_status=$?
    set -e
    if [ "$exit_status" -ne 1 ]; then
        fail_case "expected command status 1, got $exit_status: $*"
    fi
}

# Stable read-only fixtures: both modes must retain status, diagnostics channel,
# and the complete query/mutation trace. Density assertions are separate.
assert_details_parity() {
    result=$1
    shift
    cp "$stdout_file" "$case_dir/normal.stdout"
    cp "$stderr_file" "$case_dir/normal.stderr"
    cp "$command_log" "$case_dir/normal.commands"
    "run_$result" --details "$@"
    cmp -s "$case_dir/normal.stderr" "$stderr_file" ||
        fail_case "Normal/Detailed stderr differs: $*"
    cmp -s "$case_dir/normal.commands" "$command_log" ||
        fail_case "Normal/Detailed query or mutation trace differs: $*"
}

run_ok_with_pipe() {
    input=$1
    shift
    : > "$command_log"
    if ! printf '%s\n' "$input" |
        "$test_binary" "$@" > "$stdout_file" 2> "$stderr_file"; then
        fail_case "expected piped command to succeed: $*"
    fi
}

run_fail_with_pipe() {
    input=$1
    shift
    : > "$command_log"
    set +e
    printf '%s\n' "$input" |
        "$test_binary" "$@" > "$stdout_file" 2> "$stderr_file"
    exit_status=$?
    set -e
    if [ "$exit_status" -ne 1 ]; then
        fail_case "expected piped command status 1, got $exit_status: $*"
    fi
}

run_tty_ok() {
    answer=$1
    shift
    : > "$command_log"
    if ! printf '%s\n' "$answer" |
        script -qec "$test_binary $*" /dev/null > "$stdout_file" 2> "$stderr_file"; then
        fail_case "expected interactive command to succeed: $*"
    fi
}

run_tty_fail() {
    answer=$1
    shift
    : > "$command_log"
    set +e
    printf '%s\n' "$answer" |
        script -qec "$test_binary $*" /dev/null \
            > "$stdout_file" 2> "$stderr_file"
    exit_status=$?
    set -e
    if [ "$exit_status" -ne 1 ]; then
        fail_case "expected interactive command status 1, got $exit_status: $*"
    fi
}

run_tty_ok_with_eof() {
    : > "$command_log"
    if ! script -qec "$test_binary $*" /dev/null </dev/null \
        > "$stdout_file" 2> "$stderr_file"; then
        fail_case "expected interactive EOF command to succeed: $*"
    fi
}

# Keep stdin on a real PTY while redirecting both presentation streams.
# Selection availability is owned by stdin, independent of output destination.
run_redirected_tty_ok() {
    answer=$1
    shift
    : > "$command_log"
    if ! printf '%s\n' "$answer" |
        python3 "$repo_root/tests/run-with-pty.py" -- sh -c \
            'out=$1; err=$2; shift 2; exec "$@" >"$out" 2>"$err"' \
            sh "$stdout_file" "$stderr_file" "$test_binary" "$@"; then
        fail_case "expected redirected interactive command to succeed: $*"
    fi
}

# Execution evidence survives later Normal compactization. Existing Slice 3
# byte parity stays separate; here compare only command trace and ANSI controls.
assert_details_execution_parity() {
    runner=$1
    answer=$2
    shift 2
    cp "$command_log" "$case_dir/normal.commands"
    cp "$stdout_file" "$case_dir/normal.stdout"
    cp "$stderr_file" "$case_dir/normal.stderr"
    "$runner" "$answer" --details "$@"
    cmp -s "$case_dir/normal.commands" "$command_log" ||
        fail_case "Normal/Detailed execution trace differs: $*"
    python3 - "$case_dir" "$runner" <<'PYANSI'
from pathlib import Path
import re
import sys
root = Path(sys.argv[1])
ansi = re.compile(rb"\x1b\[[0-?]*[ -/]*[@-~]")
for stream in ("stdout", "stderr"):
    normal_bytes = (root / ("normal." + stream)).read_bytes()
    detailed_bytes = (root / stream).read_bytes()
    def without_candidates(data):
        return b"\n".join(row for row in data.splitlines()
                          if not re.match(rb"[0-9]+\) ", row))
    if ansi.findall(without_candidates(normal_bytes)) != ansi.findall(without_candidates(detailed_bytes)):
        raise SystemExit("Normal/Detailed non-candidate ANSI controls differ: " + stream)
    normal_rows = [row for row in normal_bytes.splitlines() if re.match(rb"[0-9]+\) ", row)]
    detailed_rows = [row for row in detailed_bytes.splitlines() if re.match(rb"[0-9]+\) ", row)]
    assert len(normal_rows) == len(detailed_rows), "provider count changed"
    for normal, detailed in zip(normal_rows, detailed_rows):
        plain = ansi.sub(b"", normal)
        assert plain.split(b") ")[0] == detailed.split(b") ")[0], "provider numbering changed"
        package = re.search(rb" package=([^ ]+)", detailed)[1]
        assert b"aur/" + package + b" " in plain, "provider order/identity changed"
        assert b"[provides: " in plain and b"source=" not in plain
        if sys.argv[2] in ("run_tty_ok", "run_tty_fail"):
            assert b"\x1b[1;35maur\x1b[0m/\x1b[1m" + package + b"\x1b[0m" in normal
            version = re.search(rb" version=([^ \r]+)", detailed)[1]
            assert b"\x1b[1;32m" + version + b"\x1b[0m" in normal
            if b"[installed]" in plain:
                assert b"\x1b[1;36m[installed]\x1b[0m" in normal
        else:
            assert b"\x1b" not in normal
        if b"[installed]" in plain:
            assert b"[installed]" in detailed

PYANSI
}

assert_contains() {
    pattern=$1
    file=$2
    if ! grep -F -- "$pattern" "$file" >/dev/null; then
        fail_case "missing expected output: $pattern"
    fi
}

assert_not_contains() {
    pattern=$1
    file=$2
    if grep -F -- "$pattern" "$file" >/dev/null; then
        fail_case "unexpected output: $pattern"
    fi
}

assert_exact_line() {
    expected=$1
    file=$2
    if ! grep -Fx -- "$expected" "$file" >/dev/null; then
        fail_case "missing expected exact line: $expected"
    fi
}

assert_not_exact_line() {
    unexpected=$1
    file=$2
    if grep -Fx -- "$unexpected" "$file" >/dev/null; then
        fail_case "unexpected exact line: $unexpected"
    fi
}

assert_exact_line_count() {
    expected=$1
    line=$2
    file=$3
    actual=$(validation_grep_count -Fxc -- "$line" "$file")
    if [ "$actual" -ne "$expected" ]; then
        fail_case "expected $expected occurrence(s) of '$line', got $actual"
    fi
}

assert_contains_count() {
    expected=$1
    pattern=$2
    file=$3
    actual=$(validation_grep_count -Fc -- "$pattern" "$file")
    if [ "$actual" -ne "$expected" ]; then
        fail_case "expected $expected line(s) containing '$pattern', got $actual"
    fi
}

assert_file_line_count() {
    expected=$1
    file=$2
    actual=$(wc -l < "$file" | tr -d ' ')
    if [ "$actual" -ne "$expected" ]; then
        fail_case "expected $expected line(s) in $file, got $actual"
    fi
}

assert_empty_file() {
    file=$1
    if [ -s "$file" ]; then
        fail_case "expected empty file: $file"
    fi
}

assert_line_immediately_after() {
    first=$1
    second=$2
    file=$3
    if ! awk -v first="$first" -v second="$second" '
        previous == first && $0 == second { found = 1 }
        { previous = $0 }
        END { if(!found) exit 1 }
    ' "$file"; then
        fail_case "expected '$second' immediately after '$first'"
    fi
}

set_repository_metadata() {
    repository=$1
    package=$2
    package_size=$3
    installed_size=$4
    printf '%s %s %s %s\n' \
        "$repository" "$package" "$package_size" "$installed_size" >> \
        "$repository_metadata_state"
}

assert_before() {
    first=$1
    second=$2
    file=$3
    first_line=$(grep -nF -- "$first" "$file" | head -n 1 | cut -d: -f1)
    second_line=$(grep -nF -- "$second" "$file" | head -n 1 | cut -d: -f1)
    if [ -z "$first_line" ] || [ -z "$second_line" ] || [ "$first_line" -ge "$second_line" ]; then
        fail_case "expected '$first' before '$second'"
    fi
}

assert_exact_command_before() {
    first=$1
    second=$2
    first_line=$(grep -nFx -- "$first" "$command_log" | head -n 1 | cut -d: -f1)
    second_line=$(grep -nFx -- "$second" "$command_log" | head -n 1 | cut -d: -f1)
    if [ -z "$first_line" ] || [ -z "$second_line" ] || [ "$first_line" -ge "$second_line" ]; then
        fail_case "expected command '$first' before '$second'"
    fi
}

assert_single_blank_before_occurrence() {
    marker=$1
    occurrence=$2
    file=$3
    if ! awk -v marker="$marker" -v occurrence="$occurrence" '
        $0 == marker {
            count++
            if(count == occurrence) {
                found = 1
                if(previous != "" || before_previous == "") bad = 1
            }
        }
        {
            before_previous = previous
            previous = $0
        }
        END {
            if(!found || bad) exit 1
        }
    ' "$file"; then
        fail_case "expected one blank line before occurrence $occurrence of: $marker"
    fi
}

assert_no_git_mutation() {
    if grep -E '^git (clone|fetch)( |$)' "$command_log" >/dev/null; then
        fail_case "fetch mutation ran before every target passed preflight"
    fi
}

assert_cache_root_absent() {
    if [ -e "$XDG_CACHE_HOME/moguet" ] || [ -L "$XDG_CACHE_HOME/moguet" ]; then
        fail_case "fetch created the cache before validation and provider preflight completed"
    fi
}

assert_no_foreign_update_mutation() {
    assert_not_contains "vercmp " "$command_log"
    if grep -E '^(git|makepkg|sudo)( |$)' "$command_log" >/dev/null ||
       grep -E '^pacman( |$)' "$command_log" >/dev/null; then
        fail_case "foreign update query unexpectedly ran a forbidden command"
    fi
}

expect_foreign_versions() {
    export MOGUET_TEST_ALPM_VERCMP_LOG=$command_log
    export MOGUET_TEST_ALPM_VERCMP_EXPECTED_LHS=2.0-1
    export MOGUET_TEST_ALPM_VERCMP_EXPECTED_RHS=1.0-1
    export MOGUET_TEST_ALPM_VERCMP_RESULT=1
    export MOGUET_TEST_ALPM_VERCMP_EXPECTED_LHS_2=2.0-1
    export MOGUET_TEST_ALPM_VERCMP_EXPECTED_RHS_2=2.0-1
    export MOGUET_TEST_ALPM_VERCMP_RESULT_2=0
}

set_foreign_inventory() {
    expect_foreign_versions
    inventory_state=$case_dir/foreign-inventory.state
    printf '%s\n' "$1" > "$inventory_state"
    export MOGUET_TEST_FOREIGN_PACKAGE_INVENTORY_STATE_FILE=$inventory_state
}

set_empty_foreign_inventory() {
    inventory_state=$case_dir/foreign-inventory.state
    : > "$inventory_state"
    export MOGUET_TEST_FOREIGN_PACKAGE_INVENTORY_STATE_FILE=$inventory_state
}

set_foreign_packages_101() {
    expect_foreign_versions
    inventory_state=$case_dir/foreign-inventory.state
    : > "$inventory_state"
    expected_updates_file=$case_dir/expected-updates
    : > "$expected_updates_file"
    package_index=1
    while [ "$package_index" -le 101 ]; do
        package_name=$(printf 'foreign-%03d' "$package_index")
        printf '%s 1.0-1 explicit\n' "$package_name" >> "$inventory_state"
        printf '%s 1.0-1 -> 2.0-1\n' "$package_name" >> "$expected_updates_file"
        package_index=$((package_index + 1))
    done
    export MOGUET_TEST_FOREIGN_PACKAGE_INVENTORY_STATE_FILE=$inventory_state
}

assert_numbered_foreign_batches() {
    actual_batches_file=$case_dir/actual-batches
    grep '^aur info-many ' "$command_log" > "$actual_batches_file"
    expected_batches_file=$case_dir/expected-batches
    printf '%s\n' \
        'aur info-many 100 foreign-001 foreign-100' \
        'aur info-many 1 foreign-101 foreign-101' > "$expected_batches_file"
    if ! diff -u "$expected_batches_file" "$actual_batches_file"; then
        fail_case "foreign query did not issue exactly one 100-package and one 1-package batch"
    fi
}

# Issue #512: both non-TTY and --noconfirm keep the strict recursive boundary.
for mode in non-tty noconfirm; do
    setup_case "deps-recursive-repository-failure-$mode"
    export MOGUET_TEST_INSPECTION_SCENARIO=deps-recursive-repository-failure
    export MOGUET_TEST_INSPECTION_REPOSITORY_FAILURE_PACKAGES=moguet-inspect-203-virtual-provider
    if [ "$mode" = noconfirm ]; then
        run_fail --noconfirm deps --recursive provider-root
    else
        run_fail deps --recursive provider-root
    fi
    assert_contains "inspection repository metadata failure" "$stderr_file"
    assert_not_exact_line "aur info moguet-inspect-203-virtual-provider" "$command_log"
    assert_not_exact_line "aur info-strict moguet-inspect-203-virtual-provider" "$command_log"
    assert_not_contains "pacman -Si " "$command_log"
    assert_not_contains "git " "$command_log"
    assert_not_contains "makepkg " "$command_log"
    assert_not_contains "sudo " "$command_log"
done

# P0-1: ordinary failureはtarget単位で集約し、元のindexに基づく空行を保って後続へ進む。
setup_case deps-partial-failure
export MOGUET_TEST_INSPECTION_SCENARIO=deps-partial-failure
run_fail deps deps-first deps-fail deps-third
assert_not_contains "Unknown dependencies:" "$stdout_file"
assert_details_parity fail deps deps-first deps-fail deps-third
assert_exact_line_count 1 "  deps-fail" "$stdout_file"
assert_before "Unresolved dependencies:" "  deps-fail" "$stdout_file"
assert_contains "Failed to inspect dependencies for deps-fail: fixture query failure" "$stderr_file"
assert_before "Package         : deps-first" "Package         : deps-third" "$stdout_file"
assert_not_contains "Package         : deps-fail" "$stdout_file"
assert_single_blank_before_occurrence "Package         : deps-third" 1 "$stdout_file"
assert_exact_command_before "aur info deps-first" "aur info deps-fail"
assert_exact_command_before "aur info deps-fail" "aur info deps-third"
echo "  ok: deps partial failure continues in target order"

setup_case deps-validation-position
export MOGUET_TEST_INSPECTION_SCENARIO=deps-validation-position
run_fail deps deps-first invalid/name deps-third
assert_contains "Failed to inspect dependencies for deps-first, invalid/name, deps-third: Invalid package name: invalid/name" "$stderr_file"
if [ -s "$command_log" ]; then
    fail_case "deps queried metadata before validating the whole invocation"
fi
echo "  ok: deps validates the whole invocation before metadata resolution"

setup_case deps-provider-order
export MOGUET_TEST_INSPECTION_SCENARIO=deps-provider-order
run_ok deps deps-provider-root
assert_details_parity ok deps deps-provider-root
assert_exact_line "      1. aur/provider-z" "$stdout_file"
assert_exact_line "      2. aur/provider-a" "$stdout_file"
assert_before "      1. aur/provider-z" "      2. aur/provider-a" "$stdout_file"
echo "  ok: deps provider numbering preserves candidate order"

# Issue #272: provider choice is numbered, metadata-complete, and shared by the
# top-level classification and recursive view in one invocation.
setup_case deps-provider-interactive-selection
export MOGUET_TEST_INSPECTION_SCENARIO=deps-provider-interactive-selection
run_tty_ok 2 deps --recursive provider-root
assert_contains "moguet-inspect-203-virtual-provider -> aur/provider-a" "$stdout_file"
assert_details_execution_parity run_tty_ok 2 deps --recursive provider-root
assert_contains_count 1 \
    ":: Choose a provider for moguet-inspect-203-virtual-provider" \
    "$stdout_file"
assert_contains \
    "2) source=AUR package=provider-a PackageBase=provider-a provided=moguet-inspect-203-virtual-provider provided-specification=moguet-inspect-203-virtual-provider version=2.0-1" \
    "$stdout_file"
assert_contains "Selected provided dependencies:" "$stdout_file"
assert_contains \
    "moguet-inspect-203-virtual-provider -> aur/provider-a" \
    "$stdout_file"
assert_contains \
    "moguet-inspect-203-virtual-provider [provided] by aur/provider-a" \
    "$stdout_file"
echo "  ok: deps shares one interactive provider choice with recursive display"

# Issue #439: redirected stdout/stderr do not turn a TTY stdin into non-TTY.
for operation in plan deps; do
    setup_case "$operation-provider-redirected-output"
    export MOGUET_TEST_INSPECTION_SCENARIO=$operation-provider-interactive-selection
    run_redirected_tty_ok 2 "$operation" provider-root
    assert_contains "2) aur/provider-a 2.0-1 [provides: moguet-inspect-203-virtual-provider]" "$stdout_file"
    python3 - "$stdout_file" <<'PYPLAIN'
from pathlib import Path
import sys
rows = [row for row in Path(sys.argv[1]).read_bytes().splitlines() if row[:1].isdigit()]
assert len(rows) == 2 and all(b"\x1b" not in row for row in rows)
PYPLAIN
    assert_details_execution_parity run_redirected_tty_ok 2 "$operation" provider-root
    assert_contains "moguet-inspect-203-virtual-provider -> aur/provider-a" "$stdout_file"
    assert_contains "2) source=AUR package=provider-a PackageBase=provider-a" "$stdout_file"
    assert_no_git_mutation
    assert_not_contains "makepkg " "$command_log"
    assert_not_contains "sudo " "$command_log"
done
echo "  ok: details preserves provider selection with redirected output"

# Issue #388: installed state is a read-only suffix on the existing numbered
# candidate lines. It neither changes candidate order nor selects a provider.
setup_case deps-provider-installed-state-presentation
export MOGUET_TEST_INSPECTION_SCENARIO=deps-provider-interactive-selection
printf '%s\n' 'provider-z 1.0-1' > "$provider_installed_state"
run_tty_ok 2 deps --recursive provider-root
assert_details_execution_parity run_tty_ok 2 deps --recursive provider-root
assert_contains \
    "1) source=AUR package=provider-z PackageBase=provider-z provided=moguet-inspect-203-virtual-provider provided-specification=moguet-inspect-203-virtual-provider version=2.0-1 [installed]" \
    "$stdout_file"
assert_contains \
    "2) source=AUR package=provider-a PackageBase=provider-a provided=moguet-inspect-203-virtual-provider provided-specification=moguet-inspect-203-virtual-provider version=2.0-1" \
    "$stdout_file"
assert_not_contains "2) source=AUR package=provider-a PackageBase=provider-a provided=moguet-inspect-203-virtual-provider provided-specification=moguet-inspect-203-virtual-provider version=2.0-1 [installed]" "$stdout_file"
assert_not_contains "[installed state unknown]" "$stdout_file"
assert_contains "alpm query provider-z" "$command_log"
assert_contains "alpm query provider-a" "$command_log"
echo "  ok: deps presents installed provider state without changing explicit selection"

setup_case deps-provider-installed-state-unknown
export MOGUET_TEST_INSPECTION_SCENARIO=deps-provider-interactive-selection
printf '%s\n' 'provider-a 2.0-1' > "$provider_installed_state"
export MOGUET_TEST_PACKAGE_METADATA_QUERY_FAILURE_PACKAGE=provider-z
run_tty_ok 1 deps --recursive provider-root
assert_details_execution_parity run_tty_ok 1 deps --recursive provider-root
assert_contains "1) source=AUR package=provider-z PackageBase=provider-z provided=moguet-inspect-203-virtual-provider provided-specification=moguet-inspect-203-virtual-provider version=2.0-1 [installed state unknown]" "$stdout_file"
assert_contains "Warning: installed state is unavailable for provider candidate provider-z:" "$stdout_file"
assert_contains \
    "moguet-inspect-203-virtual-provider -> aur/provider-z" \
    "$stdout_file"
assert_not_contains ":: Invalid choice." "$stdout_file"
echo "  ok: unknown provider state remains selectable with a separate warning"

# A cancellation is an invocation-local decision for the canonical dependency;
# the recursive pass must retain ambiguity without asking again.
setup_case deps-provider-interactive-cancel
export MOGUET_TEST_INSPECTION_SCENARIO=deps-provider-interactive-cancel
run_tty_ok q deps --recursive provider-root
assert_details_execution_parity run_tty_ok q deps --recursive provider-root
assert_contains_count 1 \
    ":: Choose a provider for moguet-inspect-203-virtual-provider" \
    "$stdout_file"
assert_not_contains "Selected provided dependencies:" "$stdout_file"
assert_contains "Ambiguous provided dependencies:" "$stdout_file"
assert_contains \
    "moguet-inspect-203-virtual-provider [ambiguous-provider]" \
    "$stdout_file"
assert_no_git_mutation
assert_not_contains "makepkg " "$command_log"
assert_not_contains "sudo " "$command_log"
echo "  ok: deps retains an explicit provider cancellation across recursive resolution"

# EOF has the same cancellation contract and must not start a second prompt.
setup_case deps-provider-interactive-eof
export MOGUET_TEST_INSPECTION_SCENARIO=deps-provider-interactive-eof
run_tty_ok_with_eof deps --recursive provider-root
assert_contains_count 1 \
    ":: Choose a provider for moguet-inspect-203-virtual-provider" \
    "$stdout_file"
assert_not_contains "Selected provided dependencies:" "$stdout_file"
assert_contains "Ambiguous provided dependencies:" "$stdout_file"
assert_no_git_mutation
assert_not_contains "makepkg " "$command_log"
assert_not_contains "sudo " "$command_log"
echo "  ok: deps retains provider EOF cancellation across recursive resolution"

# stdin pipe is never a provider-selection input source.
setup_case deps-provider-non-tty-pipe
export MOGUET_TEST_INSPECTION_SCENARIO=deps-provider-non-tty-pipe
run_ok_with_pipe 2 deps provider-root
assert_details_execution_parity run_ok_with_pipe 2 deps provider-root
assert_not_contains ":: Choose a provider for " "$stdout_file"
assert_not_contains "Selected provided dependencies:" "$stdout_file"
assert_exact_line "      1. aur/provider-z" "$stdout_file"
assert_exact_line "      2. aur/provider-a" "$stdout_file"
echo "  ok: deps ignores piped provider input and remains ambiguous"

# Issue #351 F4: incomplete candidate observations are retained for diagnostics,
# but the incomplete set is never offered to provider interaction.
setup_case deps-provider-partial-source-failure
export MOGUET_TEST_INSPECTION_SCENARIO=deps-provider-partial-failure
run_tty_ok 1 deps partial-provider-root
assert_details_execution_parity run_tty_ok 1 deps partial-provider-root
assert_not_contains ":: Choose a provider for " "$stdout_file"
assert_contains "Incomplete provider candidate observations:" "$stdout_file"
assert_contains \
    "partial-provider-virtual>=1: source metadata is incomplete" \
    "$stdout_file"
assert_contains "observed candidates: aur/partial-provider-a" "$stdout_file"
assert_contains \
    "partial-provider-virtual>=1: result=Unknown, reason=source metadata is incomplete" \
    "$stdout_file"
assert_contains \
    "Provider candidates for partial-provider-virtual>=1 are incomplete: source metadata is incomplete" \
    "$stdout_file"
echo "  ok: deps retains partial provider observations without prompting"

setup_case plan-partial-failure
export MOGUET_TEST_INSPECTION_SCENARIO=plan-partial-failure
run_ok plan plan-first plan-fail plan-third
assert_details_parity ok plan plan-first plan-fail plan-third
assert_contains "AUR package metadata for plan-fail is unavailable: fixture plan failure" "$stdout_file"
assert_before "  1. plan-first" "  2. plan-third" "$stdout_file"
assert_exact_line_count 1 "Build plan:" "$stdout_file"
assert_exact_line "  completeness: Incomplete" "$stdout_file"
assert_exact_line "  Fetch readiness: Blocked" "$stdout_file"
assert_exact_line "  Build readiness: Blocked" "$stdout_file"
assert_exact_line "  Install readiness: Blocked" "$stdout_file"
assert_exact_command_before "aur info-strict plan-first" "aur info-strict plan-fail"
assert_exact_command_before "aur info-strict plan-fail" "aur info-strict plan-third"
echo "  ok: plan retains ordinary failure as one incomplete invocation"

setup_case plan-validation-position
export MOGUET_TEST_INSPECTION_SCENARIO=plan-validation-position
run_fail plan plan-first invalid/name plan-third
assert_details_parity fail plan plan-first invalid/name plan-third
assert_contains "Invalid package name: invalid/name" "$stderr_file"
assert_not_contains "Failed to plan build order" "$stderr_file"
if [ -s "$command_log" ]; then
    fail_case "plan queried metadata before validating the whole invocation"
fi
echo "  ok: plan validates the whole invocation before metadata resolution"

setup_case plan-provider-interactive-selection
export MOGUET_TEST_INSPECTION_SCENARIO=plan-provider-interactive-selection
run_tty_ok 2 plan provider-root provider-root
assert_contains "moguet-inspect-203-virtual-provider -> aur/provider-a (selected)" "$stdout_file"
assert_details_execution_parity run_tty_ok 2 plan provider-root provider-root
assert_contains_count 1 \
    ":: Choose a provider for moguet-inspect-203-virtual-provider" \
    "$stdout_file"
assert_contains_count 1 \
    "moguet-inspect-203-virtual-provider -> aur/provider-a (selected)" \
    "$stdout_file"
assert_contains_count 1 "  1. provider-a" "$stdout_file"
assert_contains "completeness: Complete" "$stdout_file"
assert_contains "provider decision: Selected" "$stdout_file"
echo "  ok: plan reuses one interactive provider choice across targets"

assert_plan_provider_edges() {
    if ! python3 - "$@" <<'PYEDGES'
from pathlib import Path
import sys

rows = Path(sys.argv[1]).read_text(encoding="utf-8").splitlines()
edges = [row for row in rows if row.startswith("  - ") and row.endswith(" (selected)")]
expected = [
    f"  - moguet-inspect-203-virtual-provider -> aur/{provider} (selected)"
    for provider in sys.argv[2:]
]
if edges != expected:
    raise SystemExit(f"{sys.argv[1]}: expected selected edges {expected!r}, got {edges!r}")
PYEDGES
    then
        fail_case "unexpected selected provider edges in $1"
    fi
}

for provider_expression in '1-2' '1,2' '1 2' '^2' '1-2 ^2' 'a' 'all,^2'; do
    case "$provider_expression" in
        1-2) expression_case=range ;;
        1,2) expression_case=comma ;;
        '1 2') expression_case=whitespace ;;
        '^2') expression_case=exclude ;;
        '1-2 ^2') expression_case=include-exclude ;;
        a) expression_case=all ;;
        'all,^2') expression_case=all-exclude ;;
    esac
    setup_case "plan-provider-expression-$expression_case"
    export MOGUET_TEST_INSPECTION_SCENARIO=plan-provider-interactive-selection
    run_tty_ok "$provider_expression" plan provider-root provider-root
    assert_details_execution_parity \
        run_tty_ok "$provider_expression" plan provider-root provider-root
    assert_contains_count 1 \
        ":: Choose a provider for moguet-inspect-203-virtual-provider" \
        "$stdout_file"
    case "$expression_case" in
        range|comma|whitespace|all)
            assert_plan_provider_edges "$case_dir/normal.stdout" provider-z provider-a
            assert_plan_provider_edges "$stdout_file" provider-z provider-a
            assert_before "  1. provider-z" "  2. provider-a" "$stdout_file"
            ;;
        *)
            assert_plan_provider_edges "$case_dir/normal.stdout" provider-z
            assert_plan_provider_edges "$stdout_file" provider-z
            ;;
    esac
    assert_contains "provider decision: Selected" "$stdout_file"
    assert_no_git_mutation
    assert_not_contains "makepkg " "$command_log"
    assert_not_contains "sudo " "$command_log"
    assert_not_contains "pacman -S " "$command_log"
    assert_not_contains "pacman -U " "$command_log"
done
echo "  ok: public range/list/exclude/all provider expressions reach the BuildPlan"

setup_case plan-provider-invalid-atomic-retry
export MOGUET_TEST_INSPECTION_SCENARIO=plan-provider-interactive-selection
invalid_retry_input=$(printf 'a foo\n1-2')
run_tty_ok "$invalid_retry_input" plan provider-root
assert_contains_count 2 "Select providers from [1-2]" "$stdout_file"
assert_contains "Invalid provider selection token." "$stdout_file"
assert_contains_count 1 \
    "moguet-inspect-203-virtual-provider -> aur/provider-z (selected)" \
    "$stdout_file"
assert_contains_count 1 \
    "moguet-inspect-203-virtual-provider -> aur/provider-a (selected)" \
    "$stdout_file"
assert_before "Invalid provider selection token." "Build plan:" "$stdout_file"
assert_no_git_mutation
echo "  ok: invalid mixed line is discarded before plan construction"

setup_case plan-provider-exclude-all-retry
export MOGUET_TEST_INSPECTION_SCENARIO=plan-provider-interactive-selection
exclude_all_retry_input=$(printf 'a ^1-2\n1')
run_tty_ok "$exclude_all_retry_input" plan provider-root
assert_contains_count 2 "Select providers from [1-2]" "$stdout_file"
assert_contains "Provider selection is empty after exclusions." "$stdout_file"
assert_contains "Fetch/build/install: ready" "$stdout_file"
assert_not_contains "provider decision: Cancelled" "$stdout_file"
assert_contains "moguet-inspect-203-virtual-provider -> aur/provider-z (selected)" \
    "$stdout_file"
assert_not_contains "aur/provider-a (selected)" "$stdout_file"
assert_no_git_mutation
echo "  ok: exclude-all is typed invalid and retries without cancellation"

setup_case plan-provider-interactive-cancel
export MOGUET_TEST_INSPECTION_SCENARIO=plan-provider-interactive-cancel
run_tty_ok q plan provider-root provider-root
assert_contains "provider decision: Cancelled" "$stdout_file"
assert_contains "Build readiness: Blocked" "$stdout_file"
assert_details_execution_parity run_tty_ok q plan provider-root provider-root
assert_contains_count 1 \
    ":: Choose a provider for moguet-inspect-203-virtual-provider" \
    "$stdout_file"
assert_not_contains " (selected)" "$stdout_file"
assert_contains_count 1 "completeness: Incomplete" "$stdout_file"
assert_contains "provider decision: Cancelled" "$stdout_file"
assert_no_git_mutation
assert_not_contains "makepkg " "$command_log"
assert_not_contains "sudo " "$command_log"
echo "  ok: plan retains provider cancellation across multiple targets"

# Constraint-bearing dependencies retain their raw BuildPlan identity while
# cancellation evidence is looked up by the session's canonical identity.
setup_case plan-provider-constraint-q-cancel
export MOGUET_TEST_INSPECTION_SCENARIO=plan-provider-constraint-q-cancel
expect_constrained_provider_version_match
run_tty_ok q plan provider-constraint-root
assert_contains_count 1 \
    ":: Choose a provider for moguet-inspect-350-virtual-provider" \
    "$stdout_file"
assert_contains \
    "  moguet-inspect-350-virtual-provider>=1" "$stdout_file"
assert_contains "provider decision: Cancelled" "$stdout_file"
assert_not_contains "provider decision: Ambiguous" "$stdout_file"
assert_no_git_mutation
assert_not_contains "makepkg " "$command_log"
assert_not_contains "sudo " "$command_log"
echo "  ok: constrained provider q cancellation retains canonical evidence and raw identity"

setup_case plan-provider-constraint-eof-cancel
export MOGUET_TEST_INSPECTION_SCENARIO=plan-provider-constraint-eof-cancel
expect_constrained_provider_version_match
run_tty_ok_with_eof plan provider-constraint-root
assert_contains_count 1 \
    ":: Choose a provider for moguet-inspect-350-virtual-provider" \
    "$stdout_file"
assert_contains \
    "  moguet-inspect-350-virtual-provider>=1" "$stdout_file"
assert_contains "provider decision: Cancelled" "$stdout_file"
assert_not_contains "provider decision: Ambiguous" "$stdout_file"
assert_no_git_mutation
assert_not_contains "makepkg " "$command_log"
assert_not_contains "sudo " "$command_log"
echo "  ok: constrained provider EOF cancellation retains canonical evidence and raw identity"

setup_case plan-provider-constraint-non-tty
export MOGUET_TEST_INSPECTION_SCENARIO=plan-provider-constraint-non-tty
expect_constrained_provider_version_match
run_ok_with_pipe 2 plan provider-constraint-root
assert_details_execution_parity run_ok_with_pipe 2 plan provider-constraint-root
assert_not_contains ":: Choose a provider for " "$stdout_file"
assert_contains \
    "  moguet-inspect-350-virtual-provider>=1" "$stdout_file"
assert_contains "provider decision: Ambiguous" "$stdout_file"
assert_not_contains "provider decision: Cancelled" "$stdout_file"
assert_no_git_mutation
assert_not_contains "makepkg " "$command_log"
assert_not_contains "sudo " "$command_log"
echo "  ok: constrained provider non-TTY ambiguity does not invent cancellation"

setup_case plan-provider-constraint-noconfirm
export MOGUET_TEST_INSPECTION_SCENARIO=plan-provider-constraint-noconfirm
expect_constrained_provider_version_match
run_tty_ok 2 --noconfirm plan provider-constraint-root
assert_details_execution_parity run_tty_ok 2 --noconfirm plan provider-constraint-root
assert_not_contains ":: Choose a provider for " "$stdout_file"
assert_contains \
    "  moguet-inspect-350-virtual-provider>=1" "$stdout_file"
assert_contains "provider decision: Ambiguous" "$stdout_file"
assert_not_contains "provider decision: Cancelled" "$stdout_file"
assert_no_git_mutation
assert_not_contains "makepkg " "$command_log"
assert_not_contains "sudo " "$command_log"
echo "  ok: constrained provider --noconfirm ambiguity does not invent cancellation"

# --noconfirm suppresses provider selection even when stdin is a TTY.
setup_case plan-provider-noconfirm-tty
export MOGUET_TEST_INSPECTION_SCENARIO=plan-provider-noconfirm-tty
run_tty_ok a --noconfirm plan provider-root
assert_details_execution_parity run_tty_ok a --noconfirm plan provider-root
assert_not_contains ":: Choose a provider for " "$stdout_file"
assert_not_contains " (selected)" "$stdout_file"
assert_contains "Ambiguous provided dependencies:" "$stdout_file"
assert_contains "completeness: Incomplete" "$stdout_file"
assert_contains "provider decision: Ambiguous" "$stdout_file"
echo "  ok: --noconfirm keeps an ambiguous provider fail-closed on a TTY"

setup_case plan-provider-partial-source-failure
export MOGUET_TEST_INSPECTION_SCENARIO=plan-provider-partial-failure
run_tty_ok 1 plan partial-provider-root
assert_contains "provider decision: Unavailable" "$stdout_file"
assert_contains "result=Unknown" "$stdout_file"
assert_details_execution_parity run_tty_ok 1 plan partial-provider-root
assert_not_contains ":: Choose a provider for " "$stdout_file"
assert_contains "Incomplete provider candidate observations:" "$stdout_file"
assert_contains "observed candidates: aur/partial-provider-a" "$stdout_file"
assert_contains "completeness: Incomplete" "$stdout_file"
assert_contains "provider decision: Unavailable" "$stdout_file"
assert_contains \
    "partial-provider-virtual>=1: result=Unknown, reason=source metadata is incomplete" \
    "$stdout_file"
echo "  ok: plan marks partial provider metadata incomplete without prompting"

# Issue #351 F2: conflicts are invocation facts, so no candidate interaction is
# allowed before both same-root and cross-root aggregation completes.
setup_case plan-provider-conflict-before-prompt
export MOGUET_TEST_INSPECTION_SCENARIO=plan-provider-conflict-before-prompt
export MOGUET_TEST_ALPM_VERCMP_EXPECTED_LHS=2
export MOGUET_TEST_ALPM_VERCMP_EXPECTED_RHS=2
export MOGUET_TEST_ALPM_VERCMP_RESULT=0
run_tty_fail 1 plan public-conflict-single-root
assert_details_execution_parity run_tty_fail 1 plan public-conflict-single-root
assert_contains "is Conflicting" "$stdout_file"
assert_not_contains ":: Choose a provider for " "$stdout_file"
assert_no_git_mutation
echo "  ok: same-root conflict fails before provider interaction"

setup_case plan-metadata-risk-readiness
export MOGUET_TEST_INSPECTION_SCENARIO=plan-metadata-risk-readiness
run_ok plan plan-metadata-risk-root
assert_contains "conflict: plan-metadata-risk-root -> legacy-risk-package" "$stdout_file"
assert_contains "replacement: plan-metadata-risk-root -> replaced-risk-package" "$stdout_file"
assert_not_contains "source:" "$stdout_file"
assert_details_parity ok plan plan-metadata-risk-root
assert_exact_line "  completeness: Complete" "$stdout_file"
assert_exact_line "  Fetch readiness: Ready" "$stdout_file"
assert_exact_line "  Build readiness: Ready" "$stdout_file"
assert_exact_line "  Install readiness: Ready" "$stdout_file"
assert_contains "Confirmed no matching current or planned target" "$stdout_file"
assert_contains "declares conflict legacy-risk-package" "$stdout_file"
assert_contains "declares replacement replaced-risk-package" "$stdout_file"
assert_contains "this relation does not block build/install" "$stdout_file"
assert_not_contains "ConfirmedNoMatchingCurrentOrPlannedTarget" "$stdout_file"
assert_not_contains "actual relation: unassessed (#353)" "$stdout_file"
assert_not_contains "reason: package relation assessment" "$stdout_file"
echo "  ok: plan releases a complete typed no-match relation guard"

setup_case plan-split-only-readiness
export MOGUET_TEST_INSPECTION_SCENARIO=plan-split-only-readiness
run_ok plan plan-split-child
assert_contains "Install readiness: Blocked" "$stdout_file"
assert_contains "plan-split-suite" "$stdout_file"
assert_contains "target package: plan-split-child" "$stdout_file"
assert_details_parity ok plan plan-split-child
assert_exact_line "  completeness: Complete" "$stdout_file"
assert_exact_line "  Fetch readiness: Ready" "$stdout_file"
assert_exact_line "  Build readiness: Ready" "$stdout_file"
assert_exact_line "  Install readiness: Blocked" "$stdout_file"
assert_exact_line "  - package: plan-split-child" "$stdout_file"
assert_exact_line "    PackageBase: plan-split-suite" "$stdout_file"
assert_contains "reason: split package" "$stdout_file"
echo "  ok: plan preserves split PackageBase install readiness"

setup_case plan-density-attention
export MOGUET_TEST_INSPECTION_SCENARIO=plan-density-attention
run_ok plan plan-density-root
assert_exact_line "Plan targets: plan-density-root" "$stdout_file"
assert_exact_line "Fetch/build/install: ready" "$stdout_file"
assert_exact_line "Constraints: 33 satisfied or unconstrained" "$stdout_file"
assert_not_contains "result=Unconstrained" "$stdout_file"
assert_not_contains "Plan state:" "$stdout_file"
assert_not_contains "  construction:" "$stdout_file"
assert_details_parity ok plan plan-density-root
assert_contains_count 33 "result=Unconstrained" "$stdout_file"
assert_exact_line \
    "  items: 34 total, 34 normal, 0 attention-required" "$stdout_file"
assert_exact_line "  normal unconstrained dependencies: 33" "$stdout_file"
assert_contains "Confirmed no matching current or planned target" "$stdout_file"
assert_not_contains "ConfirmedNoMatchingCurrentOrPlannedTarget" "$stdout_file"
assert_not_contains "Attention-required details:" "$stdout_file"
echo "  ok: typed no-match metadata remains in the normal plan summary"

# Issue #438: the dependency inventory remains useful at Normal density.
for operation in deps plan; do
    setup_case "$operation-density-mixed"
    export MOGUET_TEST_INSPECTION_SCENARIO=plan-density-attention
    export MOGUET_TEST_PACMAN_REPO_PACKAGES='normal-dependency-0 normal-dependency-1'
    run_ok "$operation" plan-density-root
    assert_not_contains "result=Unconstrained" "$stdout_file"
    assert_not_exact_line "  None" "$stdout_file"
    assert_contains "Constraints: 33 satisfied or unconstrained" "$stdout_file"
    if [ "$operation" = deps ]; then
        assert_not_contains "Package Base" "$stdout_file"
        assert_contains "Official repo dependencies:" "$stdout_file"
        assert_contains "AUR dependencies:" "$stdout_file"
        assert_exact_line "  normal-dependency-0" "$stdout_file"
        assert_exact_line "  normal-dependency-31" "$stdout_file"
    else
        assert_exact_line "  repo: 2" "$stdout_file"
        assert_exact_line "  aur: 31" "$stdout_file"
    fi
    assert_details_parity ok "$operation" plan-density-root
    assert_contains_count 33 "result=Unconstrained" "$stdout_file"
    if [ "$operation" = deps ]; then
        assert_contains "Package Base    : plan-density-root" "$stdout_file"
        assert_exact_line "  None" "$stdout_file"
    fi

done

setup_case deps-empty-and-split
export MOGUET_TEST_INSPECTION_SCENARIO=plan-split-only-readiness
run_ok deps plan-split-child
assert_exact_line "Package Base    : plan-split-suite" "$stdout_file"
assert_exact_line "Dependencies    : 0" "$stdout_file"
assert_not_exact_line "  None" "$stdout_file"
assert_details_parity ok deps plan-split-child
assert_exact_line "  None" "$stdout_file"

# Existing metadata failure seam exercises the production relation assessment.
for operation in plan deps; do
    setup_case "$operation-relation-unavailable"
    export MOGUET_TEST_INSPECTION_SCENARIO=plan-metadata-risk-readiness
    export MOGUET_TEST_PACKAGE_METADATA_INITIALIZE_FAILURE=1
    run_ok "$operation" plan-metadata-risk-root
    assert_contains "relation judgment unavailable" "$stdout_file"
    assert_contains "Build/install is blocked" "$stdout_file"
    assert_not_contains "roots:" "$stdout_file"
    assert_details_parity ok "$operation" plan-metadata-risk-root
    assert_contains "Relation judgment unavailable" "$stdout_file"
    assert_contains "roots:" "$stdout_file"
    assert_no_git_mutation
done

for operation in plan deps; do
    setup_case "$operation-confirmed-relations"
    export MOGUET_TEST_INSPECTION_SCENARIO=plan-metadata-risk-readiness
    set_foreign_inventory 'legacy-risk-package 1 explicit
replaced-risk-package 1 explicit'
    run_ok "$operation" plan-metadata-risk-root
    assert_contains "installed conflict with legacy-risk-package" "$stdout_file"
    assert_contains "potential replacement of replaced-risk-package" "$stdout_file"
    assert_contains "no automatic replacement" "$stdout_file"
    assert_details_parity ok "$operation" plan-metadata-risk-root
    assert_contains "Installed conflict confirmed" "$stdout_file"
    assert_contains "Potential replacement impact" "$stdout_file"
    assert_no_git_mutation

    setup_case "$operation-invalid-relation"
    export MOGUET_TEST_INSPECTION_SCENARIO=plan-metadata-risk-readiness
    set_foreign_inventory 'invalid/package 1 explicit'
    run_ok "$operation" plan-metadata-risk-root
    assert_contains "invalid relation metadata or observation" "$stdout_file"
    assert_contains "Build/install is blocked" "$stdout_file"
    if [ "$operation" = plan ]; then
        assert_contains "construction: Failed" "$stdout_file"
        assert_contains "completeness: Incomplete" "$stdout_file"
    fi
    assert_details_parity ok "$operation" plan-metadata-risk-root
    assert_contains "Invalid relation metadata or observation" "$stdout_file"
    assert_contains "fail-closed" "$stdout_file"
    assert_no_git_mutation
done

# Issue #125: formatterはprivate helperのまま、repository metadataからplan表示へ流して固定する。
setup_case plan-repository-size-formatter
export MOGUET_TEST_INSPECTION_SCENARIO=plan-repository-size-formatter
MOGUET_TEST_PACMAN_REPO_PACKAGES='format-0 format-1023 format-1024 format-1152 format-1536 format-1048570 format-1048571 format-1048576 format-991730 format-5283285 format-int64-max'
export MOGUET_TEST_PACMAN_REPO_PACKAGES
set_repository_metadata core format-0 0 0
set_repository_metadata core format-1023 1023 1023
set_repository_metadata core format-1024 1024 1024
set_repository_metadata core format-1152 1152 1152
set_repository_metadata core format-1536 1536 1536
set_repository_metadata core format-1048570 1048570 1048570
set_repository_metadata core format-1048571 1048571 1048571
set_repository_metadata core format-1048576 1048576 1048576
set_repository_metadata core format-991730 991730 991730
set_repository_metadata core format-5283285 5283285 5283285
set_repository_metadata core format-int64-max 9223372036854775807 9223372036854775807
run_ok plan plan-formatter-root
assert_line_immediately_after "  packages: 11" \
    "    Package size   : 8.00 EiB" "$stdout_file"
assert_exact_line "    Installed size : 8.00 EiB" "$stdout_file"
assert_not_contains "  core/format-" "$stdout_file"
echo "  ok: plan aggregates normal repository size detail"

# success/zero/not-found/query failure/malformedは別stateとして表示し、plan statusを汚さない。
setup_case plan-repository-size-results
export MOGUET_TEST_INSPECTION_SCENARIO=plan-repository-size-results
MOGUET_TEST_PACMAN_REPO_PACKAGES='result-zero result-missing result-query-failure result-malformed result-after-failure result-later-target'
export MOGUET_TEST_PACMAN_REPO_PACKAGES
export MOGUET_TEST_PACKAGE_METADATA_QUERY_FAILURE_PACKAGE=result-query-failure
set_repository_metadata core result-zero 0 0
set_repository_metadata core result-malformed -1 4096
set_repository_metadata core result-after-failure 1024 1536
set_repository_metadata core result-later-target 2048 3072
run_ok plan plan-result-root plan-result-later-root
assert_line_immediately_after "  packages: 3" \
    "    Package size   : 3.00 KiB" "$stdout_file"
assert_exact_line "    Installed size : 4.50 KiB" "$stdout_file"
assert_exact_line "  attention: result-missing: not found" "$stdout_file"
assert_exact_line \
    "  attention: result-query-failure: Metadata       : unavailable (query failed)" \
    "$stdout_file"
assert_exact_line \
    "  attention: result-malformed: Metadata       : unavailable (invalid metadata)" \
    "$stdout_file"
assert_before "  attention: result-query-failure: Metadata       : unavailable (query failed)" \
    "  attention: result-malformed: Metadata       : unavailable (invalid metadata)" \
    "$stdout_file"
assert_before "  1. plan-result-root" "  2. plan-result-later-root" "$stdout_file"
assert_exact_line "Fetch/build/install: ready" "$stdout_file"
echo "  ok: plan repository metadata preserves zero, absence, failure, and malformed states"

# semantic lookupは(exact repository, package)、成功表示はreturned repo/packageでdedupeする。
setup_case plan-repository-size-identities
export MOGUET_TEST_INSPECTION_SCENARIO=plan-repository-size-identities
MOGUET_TEST_PACMAN_CONF_REPOSITORY_LIST='core
extra
aur'
export MOGUET_TEST_PACMAN_CONF_REPOSITORY_LIST
MOGUET_TEST_PACMAN_REPO_PACKAGES='same-package different-package same-semantic repository-aur-package'
export MOGUET_TEST_PACMAN_REPO_PACKAGES
set_repository_metadata extra same-package 1024 2048
set_repository_metadata core different-package 2048 3072
set_repository_metadata extra different-package 4096 5120
set_repository_metadata core same-semantic 6144 7168
set_repository_metadata aur repository-aur-package 8192 9216
run_ok plan plan-identity-root
assert_exact_line_count 1 "  packages: 5" "$stdout_file"
assert_exact_line "    Package size   : 21.00 KiB" "$stdout_file"
assert_exact_line "    Installed size : 26.00 KiB" "$stdout_file"
assert_exact_line "  - identity-repository-aur-virtual -> aur/repository-aur-package" "$stdout_file"
assert_exact_line "  - identity-aur-virtual -> aur/identity-aur-provider" "$stdout_file"
assert_not_exact_line "  extra/same-package" "$stdout_file"
assert_not_exact_line "  core/different-package" "$stdout_file"
assert_not_exact_line "  extra/different-package" "$stdout_file"
assert_not_exact_line "  core/same-semantic" "$stdout_file"
assert_not_exact_line "  aur/repository-aur-package" "$stdout_file"
assert_exact_line_count 1 "alpm sync-query core/same-package" "$command_log"
assert_exact_line_count 2 "alpm sync-query extra/same-package" "$command_log"
assert_exact_line_count 1 "alpm sync-query core/different-package" "$command_log"
assert_exact_line_count 1 "alpm sync-query extra/different-package" "$command_log"
assert_exact_line_count 1 "alpm sync-query core/same-semantic" "$command_log"
assert_exact_line_count 1 "alpm sync-query aur/repository-aur-package" "$command_log"
assert_not_contains "alpm sync-query stale/" "$command_log"
assert_not_contains "alpm sync-query core/identity-aur-provider" "$command_log"
assert_not_contains "alpm sync-query extra/identity-aur-provider" "$command_log"
assert_not_contains "alpm sync-query aur/identity-aur-provider" "$command_log"
assert_not_exact_line "  aur/identity-aur-provider" "$stdout_file"
assert_not_exact_line "  stale/stale-package" "$stdout_file"
echo "  ok: plan lookup/cache/display identities remain distinct and first-seen"

setup_case deps-typed-provider-display
export MOGUET_TEST_INSPECTION_SCENARIO=plan-repository-size-identities
MOGUET_TEST_PACMAN_REPO_PACKAGES='same-package different-package same-semantic repository-aur-package'
export MOGUET_TEST_PACMAN_REPO_PACKAGES
run_ok deps --recursive plan-identity-root
assert_details_parity ok deps --recursive plan-identity-root
assert_exact_line "  - identity-repository-aur-virtual [provided] by aur/repository-aur-package" "$stdout_file"
assert_exact_line "  - identity-aur-virtual [provided] by aur/identity-aur-provider" "$stdout_file"
echo "  ok: recursive dependency display preserves typed provider labels"

# AUR build units、AUR provider、ambiguous/unknown edgeだけならmetadata contextを起動しない。
setup_case plan-repository-size-no-candidates
export MOGUET_TEST_INSPECTION_SCENARIO=plan-repository-size-no-candidates
run_ok plan plan-no-metadata-root
assert_exact_line "  1. no-metadata-aur-child" "$stdout_file"
assert_exact_line "  2. no-metadata-aur-provider" "$stdout_file"
assert_not_contains "Repository package sizes:" "$stdout_file"
assert_not_contains "pacman-conf --verbose RootDir DBPath" "$command_log"
assert_not_contains "pacman-conf --repo-list" "$command_log"
assert_not_contains "alpm initialize" "$command_log"
assert_not_contains "alpm sync-register" "$command_log"
assert_not_contains "alpm sync-query" "$command_log"
echo "  ok: plan skips repository metadata calls when no eligible edge exists"

# #719 Q07-b: the selected dependency belongs to extra, even though core has the same name.
setup_case plan-repository-size-installable
export MOGUET_TEST_INSPECTION_SCENARIO=plan-repository-size-installable
set_repository_metadata core cache-shared 1024 2048
set_repository_metadata extra cache-shared 4096 8192
run_ok plan plan-cache-first plan-cache-second
assert_exact_line "    Package size   : 4.00 KiB" "$stdout_file"
assert_exact_line "    Installed size : 8.00 KiB" "$stdout_file"
assert_not_contains "alpm sync-query core/cache-shared" "$command_log"
assert_exact_line_count 1 "alpm sync-query extra/cache-shared" "$command_log"
assert_no_git_mutation

# sessionとquery cacheはcmd_plan invocation全体で共有し、invocation全体を単一planとして表示する。
setup_case plan-repository-size-multi-target-cache
export MOGUET_TEST_INSPECTION_SCENARIO=plan-repository-size-multi-target-cache
export MOGUET_TEST_PACMAN_REPO_PACKAGES=cache-shared
set_repository_metadata core cache-shared 991730 5283285
run_ok plan plan-cache-first plan-cache-second
assert_exact_line_count 1 "Repository package sizes:" "$stdout_file"
assert_exact_line_count 1 "  packages: 1" "$stdout_file"
assert_exact_line "    Package size   : 968.49 KiB" "$stdout_file"
assert_exact_line "    Installed size : 5.04 MiB" "$stdout_file"
assert_not_exact_line "  core/cache-shared" "$stdout_file"
assert_exact_line_count 1 "pacman-conf --verbose RootDir DBPath" "$command_log"
assert_exact_line_count 1 "pacman-conf --repo-list" "$command_log"
assert_exact_line_count 1 "alpm initialize" "$command_log"
assert_exact_line_count 1 "alpm sync-register core" "$command_log"
assert_exact_line_count 1 "alpm sync-register extra" "$command_log"
assert_exact_line_count 1 "alpm sync-query core/cache-shared" "$command_log"
assert_exact_line_count 1 "alpm release" "$command_log"
echo "  ok: plan shares one metadata session/query cache for the aggregate invocation"

# open failureはplan本文とexit 0を維持し、後続targetでsession openを再試行しない。
setup_case plan-repository-size-open-failure
export MOGUET_TEST_INSPECTION_SCENARIO=plan-repository-size-open-failure
MOGUET_TEST_PACMAN_REPO_PACKAGES='open-first-package open-second-package'
export MOGUET_TEST_PACMAN_REPO_PACKAGES
export MOGUET_TEST_PACKAGE_METADATA_INITIALIZE_FAILURE=1
run_ok plan plan-open-failure-first plan-open-failure-second
assert_exact_line "  1. plan-open-failure-first" "$stdout_file"
assert_exact_line "  2. plan-open-failure-second" "$stdout_file"
assert_exact_line_count 1 "Repository package sizes:" "$stdout_file"
assert_exact_line_count 1 "  Metadata       : unavailable (initialization failed)" "$stdout_file"
assert_exact_line_count 1 "pacman-conf --verbose RootDir DBPath" "$command_log"
assert_exact_line_count 1 "pacman-conf --repo-list" "$command_log"
assert_exact_line_count 1 "alpm initialize" "$command_log"
assert_not_contains "alpm sync-register" "$command_log"
assert_not_contains "alpm sync-query" "$command_log"
assert_not_contains "Failed to plan build order" "$stderr_file"
echo "  ok: plan metadata session failure is sticky and non-fatal"

# configuration failureもinvocation内で記憶し、raw command failureをplan failureへ誤分類しない。
setup_case plan-repository-size-configuration-failure
export MOGUET_TEST_INSPECTION_SCENARIO=plan-repository-size-configuration-failure
MOGUET_TEST_PACMAN_REPO_PACKAGES='open-first-package open-second-package'
export MOGUET_TEST_PACMAN_REPO_PACKAGES
export MOGUET_TEST_PACMAN_CONF_REPOSITORY_LIST_EXIT_CODE=42
run_ok plan plan-open-failure-first plan-open-failure-second
assert_exact_line_count 1 "  Metadata       : unavailable (configuration unavailable)" "$stdout_file"
assert_exact_line_count 1 "pacman-conf --verbose RootDir DBPath" "$command_log"
assert_exact_line_count 1 "pacman-conf --repo-list" "$command_log"
assert_not_contains "alpm initialize" "$command_log"
assert_not_contains "Failed to plan build order" "$stderr_file"
echo "  ok: plan metadata configuration failure is sticky and non-fatal"

# pacman search/info routingはplan presentationへ接続せず、新metadata callを増やさない。
setup_case repository-size-search-routing
export MOGUET_TEST_PACMAN_EXIT_CODE=0
run_ok -Ss --repo keyword
assert_exact_line "pacman -Ss keyword" "$command_log"
assert_not_contains "pacman-conf " "$command_log"
assert_not_contains "alpm " "$command_log"

setup_case repository-size-info-routing
export MOGUET_TEST_PACMAN_EXIT_CODE=0
run_ok -Si --repo filesystem
assert_exact_line "pacman -Si filesystem" "$command_log"
assert_not_contains "pacman-conf " "$command_log"
assert_not_contains "alpm " "$command_log"
echo "  ok: pacman -Ss/-Si routes do not initialize repository metadata"

# Handler-owned usage/option messagesも、抽出でrunner側へずらさない。
setup_case deps-empty
run_fail deps
assert_contains "Usage: moguet deps [--recursive] <pkg>..." "$stderr_file"

setup_case deps-unsupported
run_fail deps --unsupported deps-first
assert_contains "Unsupported deps option: --unsupported" "$stderr_file"
assert_contains "Usage: moguet deps [--recursive] <pkg>..." "$stderr_file"

setup_case plan-empty
run_fail plan
assert_contains "Usage: moguet plan <pkg>..." "$stderr_file"

setup_case plan-unsupported
run_fail plan --unsupported plan-first
assert_contains "Unsupported plan option: --unsupported" "$stderr_file"
assert_contains "Usage: moguet plan <pkg>..." "$stderr_file"

setup_case fetch-empty
run_fail fetch
assert_contains "Usage: moguet fetch <pkg>..." "$stderr_file"

setup_case fetch-unsupported
run_fail fetch --unsupported fetch-preflight-root
assert_contains "Unsupported fetch option: --unsupported" "$stderr_file"
assert_contains "Usage: moguet fetch <pkg>..." "$stderr_file"

setup_case fetch-validation-position
export MOGUET_TEST_INSPECTION_SCENARIO=fetch-validation-position
run_fail fetch fetch-preflight-root invalid/name fetch-after-root
assert_contains "Invalid package name: invalid/name" "$stderr_file"
if [ -s "$command_log" ]; then
    fail_case "fetch queried external metadata before all targets were valid"
fi
assert_cache_root_absent
assert_not_contains "aur info-strict fetch-after-root" "$command_log"
assert_no_git_mutation
echo "  ok: fetch validates every target before cache/network preparation"

setup_case fetch-provider-interactive-selection
export MOGUET_TEST_INSPECTION_SCENARIO=fetch-provider-interactive-selection
run_tty_ok 2 fetch provider-root
assert_contains_count 1 \
    ":: Choose a provider for moguet-inspect-203-virtual-provider" \
    "$stdout_file"
assert_contains "  1. provider-a -> https://aur.archlinux.org/provider-a.git" \
    "$stdout_file"
assert_contains "  2. provider-root -> https://aur.archlinux.org/provider-root.git" \
    "$stdout_file"
assert_contains "Selected provided dependencies:" "$stdout_file"
assert_contains \
    "moguet-inspect-203-virtual-provider -> aur/provider-a" \
    "$stdout_file"
assert_exact_line \
    "git clone https://aur.archlinux.org/provider-a.git provider-a" \
    "$command_log"
assert_exact_line \
    "git clone https://aur.archlinux.org/provider-root.git provider-root" \
    "$command_log"
assert_exact_command_before \
    "git clone https://aur.archlinux.org/provider-a.git provider-a" \
    "git clone https://aur.archlinux.org/provider-root.git provider-root"
assert_not_contains \
    "git clone https://aur.archlinux.org/provider-z.git provider-z" \
    "$command_log"
echo "  ok: fetch retrieves only the interactively selected AUR provider"

check_provider_refresh_before_clone() {
    # Require both identities in discovery, revalidation, and selected refresh.
    # The two exact searches start the first two phases, respectively.
    awk '
        $0 == "aur search-provides moguet-inspect-203-virtual-provider" {
            if (phase == 0) {
                phase = 1
            } else if (phase == 1 && saw_z && saw_a) {
                phase = 2
                saw_z = saw_a = 0
            } else {
                exit
            }
            next
        }
        /^git clone / { found_clone = 1; exit }
        phase > 0 {
            if ($0 == "aur info-strict provider-z") {
                saw_z = 1
            } else if ($0 == "aur info-strict provider-a") {
                saw_a = 1
            }
            if (phase == 2 && saw_z && saw_a) {
                phase = 3
                saw_z = saw_a = 0
            }
        }
        END { exit !(found_clone && phase == 3 && saw_z && saw_a) }
    ' "$1"
}

for provider_expression in '1-2' a; do
    setup_case "fetch-provider-multiple-selection-$provider_expression"
    export MOGUET_TEST_INSPECTION_SCENARIO=fetch-provider-interactive-selection
    run_tty_ok "$provider_expression" fetch provider-root
    assert_contains_count 1 \
        ":: Choose a provider for moguet-inspect-203-virtual-provider" \
        "$stdout_file"
    assert_contains "moguet-inspect-203-virtual-provider -> aur/provider-z" "$stdout_file"
    assert_contains "moguet-inspect-203-virtual-provider -> aur/provider-a" "$stdout_file"
    assert_exact_line_count 1 \
        "git clone https://aur.archlinux.org/provider-z.git provider-z" \
        "$command_log"
    assert_exact_line_count 1 \
        "git clone https://aur.archlinux.org/provider-a.git provider-a" \
        "$command_log"
    assert_exact_line_count 1 \
        "git clone https://aur.archlinux.org/provider-root.git provider-root" \
        "$command_log"
    assert_exact_command_before \
        "git clone https://aur.archlinux.org/provider-z.git provider-z" \
        "git clone https://aur.archlinux.org/provider-a.git provider-a"
    assert_exact_command_before \
        "git clone https://aur.archlinux.org/provider-a.git provider-a" \
        "git clone https://aur.archlinux.org/provider-root.git provider-root"
    if ! check_provider_refresh_before_clone "$command_log"; then
        fail_case "expected discovery, revalidation, and refresh for both providers before the first clone"
    fi
done
echo "  ok: public AUR range and all refresh both members and fetch both build units once"

setup_case fetch-provider-interactive-cancel
export MOGUET_TEST_INSPECTION_SCENARIO=fetch-provider-interactive-cancel
run_tty_fail q fetch provider-root
assert_contains_count 1 \
    ":: Choose a provider for moguet-inspect-203-virtual-provider" \
    "$stdout_file"
assert_not_contains "Selected provided dependencies:" "$stdout_file"
assert_contains "Ambiguous provided dependencies:" "$stdout_file"
assert_cache_root_absent
assert_no_git_mutation
echo "  ok: fetch cancellation stops before cache or Git mutation"

setup_case fetch-provider-non-tty-pipe
export MOGUET_TEST_INSPECTION_SCENARIO=fetch-provider-non-tty-pipe
run_fail_with_pipe a fetch provider-root
assert_not_contains ":: Choose a provider for " "$stdout_file"
assert_not_contains "Selected provided dependencies:" "$stdout_file"
assert_contains "Ambiguous provided dependencies:" "$stdout_file"
assert_contains "Cannot execute build plan for provider-root; ambiguous providers:" \
    "$stderr_file"
assert_cache_root_absent
assert_no_git_mutation
echo "  ok: fetch ignores piped provider input and fails before cache or Git mutation"

# P0-2: planning/guardは全rootを先に走査し、1件でも失敗すればmutationを開始しない。
setup_case fetch-preflight-barrier
export MOGUET_TEST_INSPECTION_SCENARIO=fetch-preflight-barrier
run_fail fetch fetch-preflight-root fetch-guard-root fetch-after-root
assert_contains "Failed to fetch repositories for fetch-preflight-root, fetch-guard-root, fetch-after-root: Cannot execute build plan for fetch-preflight-root, fetch-guard-root, fetch-after-root; cyclic dependencies: fetch-guard-root" "$stderr_file"
assert_exact_line "aur info-strict fetch-after-root" "$command_log"
assert_no_git_mutation
echo "  ok: fetch waits for every root preflight before mutation"

setup_case deps-constraint-unsatisfied
export MOGUET_TEST_INSPECTION_SCENARIO=deps-constraint-unsatisfied
export MOGUET_TEST_ALPM_VERCMP_EXPECTED_LHS=2.0-1
export MOGUET_TEST_ALPM_VERCMP_EXPECTED_RHS=3
export MOGUET_TEST_ALPM_VERCMP_RESULT=-1
run_ok deps constraint-unsatisfied-root
assert_contains "constraint-leaf>=3: result=Unsatisfied" "$stdout_file"
assert_details_parity ok deps constraint-unsatisfied-root
assert_contains "constraint-leaf>=3: result=Unsatisfied" "$stdout_file"
assert_contains "Dependency constraint-leaf>=3 is Unsatisfied" "$stdout_file"

setup_case deps-constraint-satisfied
export MOGUET_TEST_INSPECTION_SCENARIO=deps-constraint-satisfied
export MOGUET_TEST_ALPM_VERCMP_EXPECTED_LHS=2.0-1
export MOGUET_TEST_ALPM_VERCMP_EXPECTED_RHS=2.0-1
export MOGUET_TEST_ALPM_VERCMP_RESULT=0
run_ok deps constraint-satisfied-root
assert_exact_line "Constraints: 1 satisfied or unconstrained" "$stdout_file"
assert_not_contains "result=Satisfied" "$stdout_file"
assert_details_parity ok deps constraint-satisfied-root
assert_contains "constraint-leaf>=2.0-1: result=Satisfied" "$stdout_file"
assert_not_contains "Warning: Dependency constraint-leaf>=2.0-1" "$stdout_file"

setup_case deps-constraint-unconstrained
export MOGUET_TEST_INSPECTION_SCENARIO=deps-constraint-unconstrained
run_ok deps constraint-unconstrained-root
assert_exact_line "Constraints: 1 satisfied or unconstrained" "$stdout_file"
assert_not_contains "result=Unconstrained" "$stdout_file"
assert_details_parity ok deps constraint-unconstrained-root
assert_contains "constraint-leaf: result=Unconstrained" "$stdout_file"
assert_not_contains "Warning: Dependency constraint-leaf" "$stdout_file"

setup_case deps-constraint-unknown
export MOGUET_TEST_INSPECTION_SCENARIO=deps-constraint-unknown
run_ok deps constraint-unknown-root
assert_contains "constraint-virtual>=3: result=Unknown" "$stdout_file"
assert_contains "Dependency constraint-virtual>=3 is Unknown" "$stdout_file"
assert_details_parity ok deps constraint-unknown-root
assert_contains "constraint-virtual>=3: result=Unknown" "$stdout_file"
assert_contains "Dependency constraint-virtual>=3 is Unknown" "$stdout_file"

setup_case deps-constraint-invalid
export MOGUET_TEST_INSPECTION_SCENARIO=deps-constraint-invalid
run_fail deps constraint-invalid-root
assert_details_parity fail deps constraint-invalid-root
assert_contains "AUR package metadata constraint projection failed: constraint-invalid-root" "$stderr_file"

# Issue #351 F5: an installed exact source is distinct from repository origin,
# and local-database query failure remains a typed Unknown rather than absence.
setup_case deps-direct-owner
export MOGUET_TEST_INSPECTION_SCENARIO=deps-installed-source-classification
run_ok deps deps-first installed-display-root
assert_exact_line_count 1 "  foreign-installed" "$stdout_file"
assert_before "Package         : installed-display-root" "Unknown dependencies:" "$stdout_file"
assert_details_parity ok deps deps-first installed-display-root
assert_exact_line_count 1 "  foreign-installed" "$stdout_file"

setup_case deps-base-change
export MOGUET_TEST_INSPECTION_SCENARIO=deps-base-change
run_ok deps installed-display-root
assert_contains "replacement-base" "$stdout_file"
assert_not_contains "Unknown dependencies:" "$stdout_file"
assert_contains "Unresolved dependencies:" "$stdout_file"

setup_case deps-grandchild-owner
export MOGUET_TEST_INSPECTION_SCENARIO=deps-installed-source-classification
run_ok deps deps-parent deps-other
assert_not_contains "Unknown dependencies:" "$stdout_file"
assert_contains "Unresolved dependencies:" "$stdout_file"
assert_exact_line_count 1 "  foreign-installed" "$stdout_file"

setup_case deps-installed-source-classification
export MOGUET_TEST_INSPECTION_SCENARIO=deps-installed-source-classification
export MOGUET_TEST_PACMAN_INSTALLED_PACKAGES='foreign-installed'
run_ok deps installed-display-root
assert_details_parity ok deps installed-display-root
assert_contains "Installed dependencies:" "$stdout_file"
assert_exact_line_count 1 "  foreign-installed" "$stdout_file"
assert_before "Installed dependencies:" "  foreign-installed" "$stdout_file"
assert_before "  foreign-installed" "Official repo dependencies:" "$stdout_file"
assert_exact_line "  None" "$stdout_file"
run_ok deps --recursive installed-display-root deps-first
assert_contains "foreign-installed [installed]" "$stdout_file"
assert_not_contains "foreign-installed [unknown]" "$stdout_file"
assert_details_parity ok deps --recursive installed-display-root deps-first
assert_contains "foreign-installed [installed]" "$stdout_file"
echo "  ok: deps presents foreign installed exact packages as Installed"

setup_case deps-installed-query-failure
export MOGUET_TEST_INSPECTION_SCENARIO=deps-installed-query-failure
run_ok deps installed-query-failure-root
assert_details_parity ok deps installed-query-failure-root
assert_contains \
    "installed-query-failure>=1: result=Unknown, reason=metadata query failed" \
    "$stdout_file"
assert_contains \
    "Installed package metadata for installed-query-failure is unavailable: installed database query failure" \
    "$stdout_file"
assert_exact_line "  installed-query-failure>=1" "$stdout_file"
assert_before "Unknown dependencies:" "  installed-query-failure>=1" "$stdout_file"
run_ok deps --recursive installed-query-failure-root
assert_contains "[unknown]" "$stdout_file"
assert_contains "installed database query failure" "$stdout_file"
echo "  ok: deps distinguishes installed absence from database query failure"

setup_case plan-constraint-incomplete
export MOGUET_TEST_INSPECTION_SCENARIO=plan-constraint-incomplete
export MOGUET_TEST_ALPM_VERCMP_EXPECTED_LHS=2.0-1
export MOGUET_TEST_ALPM_VERCMP_EXPECTED_RHS=3
export MOGUET_TEST_ALPM_VERCMP_RESULT=-1
run_ok plan constraint-unsatisfied-root
assert_contains "completeness: Incomplete" "$stdout_file"
assert_contains "Build readiness: Blocked" "$stdout_file"
assert_contains "constraint-leaf>=3: result=Unsatisfied" "$stdout_file"
assert_details_parity ok plan constraint-unsatisfied-root
assert_exact_line "  completeness: Incomplete" "$stdout_file"
assert_contains "reason: constraint readiness" "$stdout_file"
assert_contains "constraint-leaf>=3: result=Unsatisfied" "$stdout_file"

setup_case fetch-constraint-firewall
export MOGUET_TEST_INSPECTION_SCENARIO=fetch-constraint-firewall
export MOGUET_TEST_ALPM_VERCMP_EXPECTED_LHS=2.0-1
export MOGUET_TEST_ALPM_VERCMP_EXPECTED_RHS=3
export MOGUET_TEST_ALPM_VERCMP_RESULT=-1
run_fail fetch constraint-unsatisfied-root
assert_contains "dependency constraint-leaf>=3 is Unsatisfied" "$stderr_file"
assert_not_contains "git " "$command_log"
echo "  ok: constraint preflight stops fetch before Git mutation"

setup_case fetch-provider-partial-source-firewall
export MOGUET_TEST_INSPECTION_SCENARIO=fetch-provider-partial-failure
run_tty_fail 1 fetch partial-provider-root
assert_not_contains ":: Choose a provider for " "$stdout_file"
assert_contains "source metadata is incomplete" "$stdout_file"
assert_cache_root_absent
assert_no_git_mutation
assert_not_contains "makepkg " "$command_log"
assert_not_contains "sudo " "$command_log"
echo "  ok: partial provider metadata blocks fetch before cache or Git mutation"

setup_case fetch-multi-target-conflict-before-prompt
export MOGUET_TEST_INSPECTION_SCENARIO=fetch-multi-target-conflict-before-prompt
export MOGUET_TEST_ALPM_VERCMP_EXPECTED_LHS=2
export MOGUET_TEST_ALPM_VERCMP_EXPECTED_RHS=2
export MOGUET_TEST_ALPM_VERCMP_RESULT=0
run_tty_fail 1 fetch public-conflict-root-a public-conflict-root-b
assert_contains "is Conflicting" "$stdout_file"
assert_not_contains ":: Choose a provider for " "$stdout_file"
assert_cache_root_absent
assert_no_git_mutation
assert_not_contains "makepkg " "$command_log"
assert_not_contains "sudo " "$command_log"
echo "  ok: cross-target conflict fails before provider interaction or mutation"

# execution phaseの失敗はentry単位。aggregate planの後続entryへ進む。
setup_case fetch-entry-continue
export MOGUET_TEST_INSPECTION_SCENARIO=fetch-entry-continue
export MOGUET_TEST_GIT_CLONE_FAIL_DESTINATION=fetch-entry-fail
run_fail fetch fetch-exec-root fetch-later-root
assert_contains "Failed to fetch repositories for fetch-exec-root, fetch-later-root: Failed to clone fetch-entry-fail." "$stderr_file"
assert_exact_line "git clone https://aur.archlinux.org/fetch-entry-fail.git fetch-entry-fail" "$command_log"
assert_exact_line "git clone https://aur.archlinux.org/fetch-entry-after.git fetch-entry-after" "$command_log"
assert_exact_line "git clone https://aur.archlinux.org/fetch-exec-root.git fetch-exec-root" "$command_log"
assert_exact_line "git clone https://aur.archlinux.org/fetch-later-root.git fetch-later-root" "$command_log"
assert_exact_command_before "git clone https://aur.archlinux.org/fetch-entry-fail.git fetch-entry-fail" "git clone https://aur.archlinux.org/fetch-entry-after.git fetch-entry-after"
assert_exact_command_before "git clone https://aur.archlinux.org/fetch-entry-after.git fetch-entry-after" "git clone https://aur.archlinux.org/fetch-exec-root.git fetch-exec-root"
assert_exact_command_before "git clone https://aur.archlinux.org/fetch-exec-root.git fetch-exec-root" "git clone https://aur.archlinux.org/fetch-later-root.git fetch-later-root"
actual_clone_file=$case_dir/actual-clones
grep '^git clone ' "$command_log" > "$actual_clone_file"
expected_clone_file=$case_dir/expected-clones
printf '%s\n' \
    'git clone https://aur.archlinux.org/fetch-entry-fail.git fetch-entry-fail' \
    'git clone https://aur.archlinux.org/fetch-entry-after.git fetch-entry-after' \
    'git clone https://aur.archlinux.org/fetch-exec-root.git fetch-exec-root' \
    'git clone https://aur.archlinux.org/fetch-later-root.git fetch-later-root' > "$expected_clone_file"
if ! diff -u "$expected_clone_file" "$actual_clone_file"; then
    fail_case "fetch execution did not visit each entry exactly once in plan/root order"
fi
last_plan_line=$(grep -nFx -- "aur info-strict fetch-later-root" "$command_log" | tail -n 1 | cut -d: -f1)
first_fetch_line=$(grep -nF -- "git clone " "$command_log" | head -n 1 | cut -d: -f1)
if [ -z "$last_plan_line" ] || [ -z "$first_fetch_line" ] || [ "$last_plan_line" -ge "$first_fetch_line" ]; then
    fail_case "fetch execution started before the later root completed planning"
fi
echo "  ok: fetch entry failure continues through the plan and later roots"

# foreign inventoryが空ならAUR queryへ進まず、従来messageとstatus 0を維持する。
setup_case foreign-empty
set_empty_foreign_inventory
run_ok -Qua
assert_contains "No foreign packages found." "$stdout_file"
assert_file_line_count 2 "$stdout_file"
assert_empty_file "$stderr_file"
assert_not_exact_line "pacman -Qm" "$command_log"
assert_exact_line_count 1 "alpm release" "$command_log"
assert_not_contains "aur " "$command_log"
assert_not_contains "Checking package" "$stdout_file"
assert_no_foreign_update_mutation
echo "  ok: empty foreign inventory returns success without AUR queries"

# inventory failureは正常emptyへ落とさず、AUR RPCと版比較を開始しない。
setup_case foreign-inventory-failure
set_foreign_inventory 'foreign-never-queried 1.0-1 explicit'
export MOGUET_TEST_PACKAGE_METADATA_INITIALIZE_FAILURE=1
run_fail -Qua
assert_contains "Failed to initialize foreign package inventory" "$stderr_file"
assert_file_line_count 1 "$stdout_file"
assert_file_line_count 1 "$stderr_file"
assert_not_contains "No foreign packages found." "$stdout_file"
assert_not_contains "aur " "$command_log"
assert_not_contains "alpm-compare " "$command_log"
assert_not_contains "Checking package" "$stdout_file"
assert_no_foreign_update_mutation
echo "  ok: foreign inventory failure stops before AUR query"

# P0-3: 101 packageを100+1へ分け、emptyだったbatchだけper-package fallbackする。
setup_case foreign-batch-fallback
export MOGUET_TEST_INSPECTION_SCENARIO=foreign-fallback
set_foreign_packages_101
run_ok -Qua
assert_exact_line "aur info-many 100 foreign-001 foreign-100" "$command_log"
assert_exact_line "aur info-many 1 foreign-101 foreign-101" "$command_log"
assert_exact_command_before "alpm release" "aur info-many 100 foreign-001 foreign-100"
assert_not_exact_line "pacman -Qm" "$command_log"
assert_numbered_foreign_batches
assert_exact_command_before "aur info-many 100 foreign-001 foreign-100" "aur info-strict foreign-001"
assert_exact_command_before "aur info-strict foreign-100" "aur info-many 1 foreign-101 foreign-101"
assert_not_contains "aur info-strict foreign-101" "$command_log"
fallback_count=$(validation_grep_count -c '^aur info-strict ' "$command_log")
if [ "$fallback_count" -ne 100 ]; then
    fail_case "expected 100 per-package fallback calls, got $fallback_count"
fi
actual_updates_file=$case_dir/actual-updates
grep -E '^foreign-[0-9][0-9][0-9] 1\.0-1 -> 2\.0-1$' "$stdout_file" > "$actual_updates_file"
if ! diff -u "$expected_updates_file" "$actual_updates_file"; then
    fail_case "foreign updates did not preserve installed package order"
fi
echo "  ok: foreign query batches 101 packages and scopes empty-result fallback"

# fallback中のschema/semantic response errorもordinary failureへ落とさず即時伝播する。
setup_case foreign-fallback-schema-failure
export MOGUET_TEST_INSPECTION_SCENARIO=foreign-fallback-schema-failure
set_foreign_packages_101
run_fail -Qua
assert_contains "schema fallback failure" "$stderr_file"
assert_not_contains "Failed to fetch AUR info:" "$stderr_file"
assert_exact_line "aur info-many 100 foreign-001 foreign-100" "$command_log"
assert_exact_line "aur info-strict foreign-001" "$command_log"
assert_not_contains "aur info-strict foreign-002" "$command_log"
fallback_schema_info_many_count=$(validation_grep_count \
    -c '^aur info-many ' "$command_log")
if [ "$fallback_schema_info_many_count" -ne 1 ]; then
    fail_case "fallback AurRpcResponseError should stop before the second batch"
fi
assert_not_contains "Checking package" "$stdout_file"
echo "  ok: foreign fallback AurRpcResponseError escapes the batch loop"

# ordinary batch failureはaggregate failureにしつつ、次batchと最終package走査を続ける。
setup_case foreign-ordinary-failure
export MOGUET_TEST_INSPECTION_SCENARIO=foreign-ordinary-failure
set_foreign_packages_101
run_fail -Qua
assert_contains "Failed to fetch AUR info: ordinary batch failure" "$stderr_file"
assert_exact_line "aur info-many 100 foreign-001 foreign-100" "$command_log"
assert_exact_line "aur info-many 1 foreign-101 foreign-101" "$command_log"
assert_numbered_foreign_batches
assert_exact_command_before "aur info-many 100 foreign-001 foreign-100" "aur info-many 1 foreign-101 foreign-101"
if grep -E '^aur info(-strict)? ' "$command_log" >/dev/null; then
    fail_case "ordinary batch failure unexpectedly entered per-package fallback"
fi
assert_not_contains "Checking package" "$stdout_file"
assert_details_parity fail -Qua
assert_contains "Checking package 1/101: foreign-001" "$stdout_file"
assert_not_contains "AUR metadata unavailable for foreign package:" "$stderr_file"
for output in "$case_dir/normal.stdout" "$stdout_file"; do
    assert_contains_count 100 "AUR metadata unavailable for foreign package:" "$output"
    assert_not_contains "Foreign package not found in AUR:" "$output"
    assert_before "AUR metadata unavailable for foreign package: foreign-001" "foreign-101 1.0-1 -> 2.0-1" "$output"
    assert_exact_line "foreign-101 1.0-1 -> 2.0-1" "$output"
done
assert_no_foreign_update_mutation
echo "  ok: foreign ordinary batch failure continues with aggregate failure"

# schema/semantic response errorはordinary failureとして握らず、後続batchへ進めない。
setup_case foreign-schema-failure
export MOGUET_TEST_INSPECTION_SCENARIO=foreign-schema-failure
set_foreign_packages_101
run_fail -Qua
assert_contains "schema batch failure" "$stderr_file"
assert_not_contains "Failed to fetch AUR info:" "$stderr_file"
info_many_count=$(validation_grep_count -c '^aur info-many ' "$command_log")
if [ "$info_many_count" -ne 1 ]; then
    fail_case "AurRpcResponseError should stop before the second batch"
fi
assert_not_contains "Checking package" "$stdout_file"
echo "  ok: foreign AurRpcResponseError escapes the batch loop"

# result mapのkey順ではなく、libalpm local inventory順でwarning/updateを表示する。
setup_case foreign-display-order
export MOGUET_TEST_INSPECTION_SCENARIO=foreign-order
set_foreign_inventory 'foreign-order-z 1.0-1 explicit
foreign-order-missing 1.0-1
foreign-order-a 1.0-1'
run_ok --details -Qua
assert_before "Checking package 1/3: foreign-order-z" "Checking package 2/3: foreign-order-missing" "$stdout_file"
assert_before "Checking package 2/3: foreign-order-missing" "Checking package 3/3: foreign-order-a" "$stdout_file"
assert_contains "Foreign package not found in AUR: foreign-order-missing" "$stdout_file"
assert_before "Checking package 1/3: foreign-order-z" "foreign-order-z 1.0-1 -> 2.0-1" "$stdout_file"
assert_before "foreign-order-z 1.0-1 -> 2.0-1" "Checking package 2/3: foreign-order-missing" "$stdout_file"
assert_before "Checking package 2/3: foreign-order-missing" "Foreign package not found in AUR: foreign-order-missing" "$stdout_file"
assert_before "Foreign package not found in AUR: foreign-order-missing" "Checking package 3/3: foreign-order-a" "$stdout_file"
assert_before "Checking package 3/3: foreign-order-a" "foreign-order-a 1.0-1 -> 2.0-1" "$stdout_file"
actual_updates_file=$case_dir/actual-updates
grep -E '^foreign-order-(z|a) 1\.0-1 -> 2\.0-1$' "$stdout_file" > "$actual_updates_file"
expected_updates_file=$case_dir/expected-updates
printf '%s\n' \
    'foreign-order-z 1.0-1 -> 2.0-1' \
    'foreign-order-a 1.0-1 -> 2.0-1' > "$expected_updates_file"
if ! diff -u "$expected_updates_file" "$actual_updates_file"; then
    fail_case "foreign update lines did not preserve installed package order"
fi
echo "  ok: foreign warning and update display preserves installed order"

# up-to-dateとAUR非存在を同じbatchで分類し、query-only境界を維持する。
setup_case foreign-classification
export MOGUET_TEST_INSPECTION_SCENARIO=foreign-classification
set_foreign_inventory 'foreign-up-to-date 2.0-1 dependency
foreign-non-aur 1.0-1'
run_ok -Qua
assert_exact_line_count 0 "pacman -Qm" "$command_log"
assert_exact_line_count 1 "aur info-many 2 foreign-up-to-date foreign-non-aur" "$command_log"
assert_not_contains "aur info-strict foreign-" "$command_log"
assert_exact_line_count 1 "alpm-compare 2.0-1 2.0-1" "$command_log"
assert_not_contains "foreign-up-to-date 2.0-1 ->" "$stdout_file"
assert_contains "Foreign package not found in AUR: foreign-non-aur" "$stdout_file"
assert_file_line_count 4 "$stdout_file"
assert_not_contains "Checking package" "$stdout_file"
assert_empty_file "$stderr_file"
assert_no_foreign_update_mutation
echo "  ok: foreign query classifies up-to-date and non-AUR without mutation"

# exact AUR suffix candidateはfalse UpToDateへ丸めず、package/reasonを
# version arrowなしで表示する。suffixだけのnon-AUR packageは昇格しない。
setup_case foreign-devel-requires-check
export MOGUET_TEST_INSPECTION_SCENARIO=foreign-devel-requires-check
set_foreign_inventory 'split-cli 2.0-1 explicit
split-child-git 2.0-1 dependency
non-aur-git 2.0-1 explicit'
run_ok -Qua --devel
assert_contains \
    "split-cli: devel package update status requires check (suffix candidate only: PackageBase split-suite-git; authoritative build provenance is unavailable)." \
    "$stdout_file"
assert_contains \
    "split-child-git: devel package update status requires check (installed package suffix candidate only; authoritative build provenance is unavailable)." \
    "$stdout_file"
assert_contains "Foreign package not found in AUR: non-aur-git" "$stdout_file"
assert_not_contains "split-cli 2.0-1 ->" "$stdout_file"
assert_not_contains "split-child-git 2.0-1 ->" "$stdout_file"
assert_not_contains "non-aur-git: devel package" "$stdout_file"
assert_no_foreign_update_mutation
echo "  ok: foreign devel suffix candidates are visible RequiresCheck states"

# Current devel decisions preserve their basis and never invent a version arrow.
for decision in different same requires-check unsupported unknown; do
    setup_case "foreign-authoritative-$decision"
    export MOGUET_TEST_INSPECTION_SCENARIO="foreign-authoritative-$decision"
    set_foreign_inventory 'observed-git 2.0-1 explicit'
    if [ "$decision" = unknown ]; then run_fail -Qua --devel; else run_ok -Qua --devel; fi
    assert_not_contains 'observed-git 2.0-1 ->' "$stdout_file"
    case $decision in
        different) assert_contains 'observed-git 2.0-1 [Git revision update available]' "$stdout_file" ;;
        same) assert_not_contains '[Git revision update available]' "$stdout_file" ;;
        unknown) assert_contains 'Devel Git observation failed' "$stderr_file" ;;
        requires-check)
            assert_contains 'local authority is unavailable or has changed' "$stdout_file"
            assert_contains 'build provenance is missing' "$stdout_file"
            assert_contains 'PackageBase observed-git' "$stdout_file"
            ;;
        unsupported) assert_contains 'Devel automatic update is unsupported' "$stdout_file" ;;
    esac
    assert_no_foreign_update_mutation
done

# The resolved public policy controls the common query, not each result kind.
for configured in missing false true; do
    for cli in unset --devel --no-devel; do
        setup_case "devel-policy-$configured-${cli#--}"
        export MOGUET_TEST_INSPECTION_SCENARIO=foreign-authoritative-different
        set_foreign_inventory 'observed-git 2.0-1 explicit'
        if [ "$configured" != missing ]; then
            mkdir -p "$XDG_CONFIG_HOME/moguet"
            printf 'schema_version = 1\n[updates]\ndevel = %s\n' "$configured" > "$XDG_CONFIG_HOME/moguet/config.toml"
        fi
        expected=$configured
        [ "$expected" != missing ] || expected=false
        [ "$cli" != --devel ] || expected=true
        [ "$cli" != --no-devel ] || expected=false
        if [ "$cli" = unset ]; then run_ok -Qua; else run_ok -Qua "$cli"; fi
        if [ "$expected" = true ]; then
            assert_contains 'observed-git 2.0-1 [Git revision update available]' "$stdout_file"
            assert_contains 'tracking observation' "$command_log"
        else
            assert_not_contains '[Git revision update available]' "$stdout_file"
            assert_not_contains 'requires check' "$stdout_file"
            assert_not_contains 'tracking observation' "$command_log"
        fi
        assert_no_foreign_update_mutation
    done
done
setup_case devel-off-version-update
export MOGUET_TEST_INSPECTION_SCENARIO=foreign-authoritative-unknown
set_foreign_inventory 'observed-git 1.0-1 explicit'
run_ok -Qua --no-devel
assert_contains 'observed-git 1.0-1 -> 2.0-1' "$stdout_file"
assert_not_contains 'tracking observation' "$command_log"
assert_no_foreign_update_mutation

# #719 Q01 narrows #673: only bare -Qau retains the version-only compatibility route.
setup_case devel-config-reverse
export MOGUET_TEST_INSPECTION_SCENARIO=foreign-authoritative-different
set_foreign_inventory 'observed-git 2.0-1 explicit'
mkdir -p "$XDG_CONFIG_HOME/moguet"
printf 'schema_version = 1\n[updates]\ndevel = true\n' > "$XDG_CONFIG_HOME/moguet/config.toml"
run_ok -Qau
assert_not_contains 'tracking observation' "$command_log"
assert_not_contains '[Git revision update available]' "$stdout_file"
assert_no_foreign_update_mutation
for arg in observed-git --needed; do
    run_fail -Qua "$arg"
    assert_contains "Unsupported foreign update query" "$stderr_file"
    assert_not_contains 'tracking observation' "$command_log"
    assert_no_foreign_update_mutation
done

# #547 / #714: an unavailable comparison stays recoverable, with no update arrow.
for version in -h --help; do
    setup_case "foreign-unavailable-$version"
    export MOGUET_TEST_INSPECTION_SCENARIO=foreign-classification
    export MOGUET_TEST_INSPECTION_FOREIGN_VERSION=$version
    set_foreign_inventory 'foreign-up-to-date 1.0-1 unknown
foreign-non-aur 1.0-1'
    run_ok -Qua
    assert_not_contains "alpm-compare " "$command_log"
    assert_contains "Failed to compare versions: 1.0-1 -> $version" "$stdout_file"
    assert_not_contains "foreign-up-to-date 1.0-1 ->" "$stdout_file"
    assert_contains "Foreign package not found in AUR: foreign-non-aur" "$stdout_file"
    assert_no_foreign_update_mutation
done
echo "  ok: unavailable foreign version comparison remains fail-closed"

# Issue #353 Slice 5: typed relation results are localized only at
# presentation time and retain the same readiness authority.
command -v localedef >/dev/null 2>&1 ||
    fail_case "localedef is required for plan localization coverage"
locale_root=$tmp_dir/locale
mkdir -p "$locale_root"
localedef --no-archive -i en_US -f UTF-8 "$locale_root/en_US.UTF-8"
(
    export LOCPATH=$locale_root LANG=en_US.UTF-8 LC_ALL=en_US.UTF-8 LANGUAGE=ja
    setup_case foreign-authoritative-requires-check-ja
    export MOGUET_TEST_INSPECTION_SCENARIO=foreign-authoritative-requires-check
    set_foreign_inventory 'observed-child 2.0-1 explicit'
    run_ok -Qua --devel
    assert_contains "PackageBase observed-suite" "$stdout_file"
    assert_contains "observed-child" "$stdout_file"
    assert_contains "ビルド来歴がありません" "$stdout_file"
    assert_not_contains "observed-child 2.0-1 ->" "$stdout_file"
    assert_no_foreign_update_mutation

    setup_case foreign-ordinary-failure-ja
    export MOGUET_TEST_INSPECTION_SCENARIO=foreign-ordinary-failure
    set_foreign_packages_101
    run_fail -Qua
    assert_details_parity fail -Qua
    assert_contains "AUR 情報を取得できませんでした: ordinary batch failure" "$stderr_file"
    assert_not_contains "AUR メタデータを取得できませんでした" "$stderr_file"
    assert_contains "パッケージを確認中 1/101: foreign-001" "$stdout_file"
    for output in "$case_dir/normal.stdout" "$stdout_file"; do
        assert_contains_count 100 "AUR メタデータを取得できませんでした" "$output"
        assert_not_contains "AURに外部パッケージが見つかりません" "$output"
        assert_before "外部パッケージ foreign-100 の AUR メタデータを取得できませんでした" "foreign-101 1.0-1 -> 2.0-1" "$output"
    done
    assert_no_foreign_update_mutation

    setup_case foreign-absence-ja
    export MOGUET_TEST_INSPECTION_SCENARIO=foreign-order
    set_foreign_inventory 'foreign-order-z 1.0-1
foreign-order-missing 1.0-1
foreign-order-a 1.0-1'
    run_ok -Qua
    assert_details_parity ok -Qua
    for output in "$case_dir/normal.stdout" "$stdout_file"; do
        assert_not_contains "AUR メタデータを取得できませんでした" "$output"
        assert_before "AURに外部パッケージが見つかりません: foreign-order-missing" "foreign-order-a 1.0-1 -> 2.0-1" "$output"
    done
    assert_no_foreign_update_mutation
)
setup_case foreign-devel-requires-check-ja
export MOGUET_TEST_INSPECTION_SCENARIO=foreign-devel-requires-check
set_foreign_inventory 'split-cli 2.0-1 explicit
split-child-git 2.0-1 dependency
non-aur-git 2.0-1 explicit'
LOCPATH=$locale_root \
LANG=en_US.UTF-8 \
LC_ALL=en_US.UTF-8 \
LANGUAGE=ja \
    run_ok -Qua --devel
assert_contains \
    "split-cli: devel packageの更新状態は確認が必要です（suffix候補のみ: PackageBase split-suite-git、authoritativeなbuild provenanceは利用できません）。" \
    "$stdout_file"
assert_contains \
    "split-child-git: devel packageの更新状態は確認が必要です（installed package suffix候補のみ、authoritativeなbuild provenanceは利用できません）。" \
    "$stdout_file"
assert_not_contains "split-cli 2.0-1 ->" "$stdout_file"
assert_no_foreign_update_mutation
echo "  ok: foreign devel RequiresCheck presentation is localized"
# Both localized density modes keep typed constraint and relation attention.
for operation in plan deps; do
    setup_case "$operation-normal-ja"
    export MOGUET_TEST_INSPECTION_SCENARIO=plan-density-attention
    LOCPATH=$locale_root LANG=en_US.UTF-8 LC_ALL=en_US.UTF-8 LANGUAGE=ja \
        run_ok "$operation" plan-density-root
    assert_exact_line "制約: 33件は充足または制約なし" "$stdout_file"
    assert_not_contains "結果=制約なし" "$stdout_file"
    assert_not_contains "Plan targets:" "$stdout_file"
    if [ "$operation" = plan ]; then
        assert_exact_line "プラン対象: plan-density-root" "$stdout_file"
        assert_exact_line "取得/ビルド/インストール: 準備完了" "$stdout_file"
    fi
    setup_case "$operation-normal-failure-ja"
    export MOGUET_TEST_INSPECTION_SCENARIO=plan-metadata-risk-readiness
    export MOGUET_TEST_PACKAGE_METADATA_INITIALIZE_FAILURE=1
    LOCPATH=$locale_root LANG=en_US.UTF-8 LC_ALL=en_US.UTF-8 LANGUAGE=ja \
        run_ok "$operation" plan-metadata-risk-root
    assert_contains "関係を確定できません" "$stdout_file"
    assert_contains "ビルド/インストールは実行不可です" "$stdout_file"
    assert_not_contains "relation judgment unavailable" "$stdout_file"
done

setup_case plan-localized-semantic-parity
export MOGUET_TEST_INSPECTION_SCENARIO=plan-metadata-risk-readiness
LOCPATH=$locale_root \
LANG=en_US.UTF-8 \
LC_ALL=en_US.UTF-8 \
LANGUAGE=ja \
    run_ok --details plan plan-metadata-risk-root
assert_exact_line "プラン状態:" "$stdout_file"
assert_exact_line "  構築状態: 構築済み" "$stdout_file"
assert_exact_line "  完全性: 完全" "$stdout_file"
assert_exact_line "  プロバイダー判断: 一意" "$stdout_file"
assert_exact_line "  取得の実行準備: 準備完了" "$stdout_file"
assert_exact_line "  ビルドの実行準備: 準備完了" "$stdout_file"
assert_exact_line "  インストールの実行準備: 準備完了" "$stdout_file"
assert_contains "現在または計画中の一致対象なしを確認" "$stdout_file"
assert_contains "競合 legacy-risk-package を宣言" "$stdout_file"
assert_contains "置換 replaced-risk-package を宣言" "$stdout_file"
assert_contains "この関係だけを理由にビルド/インストールを停止しません" \
    "$stdout_file"
assert_not_contains "ConfirmedNoMatchingCurrentOrPlannedTarget" "$stdout_file"
assert_not_contains "実際の関係は未評価" "$stdout_file"
assert_not_contains "確認が必要な詳細:" "$stdout_file"
echo "  ok: Japanese plan presentation preserves typed NoMatch readiness"

setup_case plan-localized-split-readiness
export MOGUET_TEST_INSPECTION_SCENARIO=plan-split-only-readiness
LOCPATH=$locale_root \
LANG=en_US.UTF-8 \
LC_ALL=en_US.UTF-8 \
LANGUAGE=ja \
    run_ok --details plan plan-split-child
assert_exact_line "  構築状態: 構築済み" "$stdout_file"
assert_exact_line "  完全性: 完全" "$stdout_file"
assert_exact_line "  取得の実行準備: 準備完了" "$stdout_file"
assert_exact_line "  ビルドの実行準備: 準備完了" "$stdout_file"
assert_exact_line "  インストールの実行準備: 実行不可" "$stdout_file"
assert_exact_line "  - パッケージ: plan-split-child" "$stdout_file"
assert_exact_line "    PackageBase: plan-split-suite" "$stdout_file"
assert_contains "理由: 分割パッケージ" "$stdout_file"
assert_contains \
    "必要な対応: PackageBase集合ライフサイクルを使用" "$stdout_file"
echo "  ok: Japanese plan presentation preserves split readiness and PackageBase"

setup_case plan-localized-incomplete
export MOGUET_TEST_INSPECTION_SCENARIO=plan-partial-failure
LOCPATH=$locale_root \
LANG=en_US.UTF-8 \
LC_ALL=en_US.UTF-8 \
LANGUAGE=ja \
    run_ok --details plan plan-first plan-fail plan-third
assert_exact_line "  構築状態: 構築済み" "$stdout_file"
assert_exact_line "  完全性: 不完全" "$stdout_file"
assert_exact_line "  取得の実行準備: 実行不可" "$stdout_file"
assert_exact_line "  ビルドの実行準備: 実行不可" "$stdout_file"
assert_exact_line "  インストールの実行準備: 実行不可" "$stdout_file"
echo "  ok: Japanese plan presentation preserves incomplete blocked readiness"

echo "command inspection characterization tests: all checks passed"
