#!/bin/sh
set -eu

# Assertions target the canonical untranslated CLI output.
# Do not inherit locale settings from the invoking environment.
LANG=C
LC_ALL=C
export LANG LC_ALL
unset LANGUAGE

test_binary=$1
config_test_binary=$2
upgrade_metadata_test_binary=$3
repo_root=$(CDPATH= cd "$(dirname "$0")/.." && pwd)
MOGUET_TEST_REPOSITORY_ROOT=$repo_root
export MOGUET_TEST_REPOSITORY_ROOT
. "$repo_root/tests/test-command-safety.sh"
. "$repo_root/scripts/validation-status.sh"
tmp_dir=$(mktemp -d)

cleanup() {
    rm -rf "$tmp_dir"
}
trap cleanup EXIT INT TERM

# Interactive diff/update-status branches are exercised through a real PTY,
# without adding prompt controls to the production API.
if ! command -v script >/dev/null 2>&1; then
    echo "script(1) is required for source-build tests" >&2
    exit 1
fi
ln -s "$test_binary" "$tmp_dir/moguet-test"
ln -s "$config_test_binary" "$tmp_dir/moguet-config-test"
ln -s "$upgrade_metadata_test_binary" "$tmp_dir/moguet-upgrade-metadata-test"
test_runner=$tmp_dir/moguet-test
config_test_runner=$tmp_dir/moguet-config-test
upgrade_metadata_test_runner=$tmp_dir/moguet-upgrade-metadata-test

export PATH=$repo_root/tests/stubs:/usr/bin:/bin
require_exact_test_command pacman-conf "$repo_root/tests/stubs/pacman-conf"
require_exact_test_command makepkg "$repo_root/tests/stubs/makepkg"
require_exact_test_command pacman "$repo_root/tests/stubs/pacman"
require_exact_test_command sudo "$repo_root/tests/stubs/sudo"
require_exact_test_command git "$repo_root/tests/stubs/git"
upgrade_metadata_path=$repo_root/tests/stubs/upgrade-baseline-metadata:$PATH
(
    PATH=$upgrade_metadata_path
    export PATH
    require_exact_test_command pacman-conf \
        "$repo_root/tests/stubs/upgrade-baseline-metadata/pacman-conf"
)
official_url=https://gitlab.archlinux.org/archlinux/packaging/packages/clean-root.git

setup_case() {
    case_name=$1
    case_dir=$tmp_dir/cases/$case_name
    command_log=$case_dir/commands.log
    editor_argv_log=$case_dir/editor-argv.log
    output_file=$case_dir/output
    config_file=$case_dir/config.toml
    checkout_dir=$case_dir/xdg-cache/moguet/clean-root
    source_preference_dir=$case_dir/xdg-config/moguet/source-build.d
    package_metadata_state=$case_dir/package-metadata-state
    repository_metadata_state=$case_dir/repository-metadata-state

    mkdir -p \
        "$case_dir/home" "$case_dir/xdg-config" \
        "$case_dir/xdg-state" "$case_dir/xdg-cache"
    chmod 0700 "$case_dir/xdg-config"
    : > "$command_log"
    : > "$editor_argv_log"
    : > "$package_metadata_state"
    printf 'core clean-root 1 1\n' > "$repository_metadata_state"
    printf '%s\n' 'schema_version = 1' > "$config_file"
    export HOME=$case_dir/home
    export XDG_CONFIG_HOME=$case_dir/xdg-config
    export XDG_STATE_HOME=$case_dir/xdg-state
    export XDG_CACHE_HOME=$case_dir/xdg-cache
    export MOGUET_TEST_COMMAND_LOG=$command_log
    export MOGUET_TEST_PACMAN_REPO_PACKAGES=clean-root
    export MOGUET_TEST_PACMAN_EXIT_CODE=1
    export MOGUET_TEST_SUDO_EXIT_CODE=0
    export MOGUET_TEST_MAKEPKG_EXIT_CODE=0
    export MOGUET_TEST_PACKAGE_METADATA_STATE_FILE=$package_metadata_state
    export MOGUET_TEST_PACKAGE_METADATA_EVENT_LOG=$command_log
    export MOGUET_TEST_REPOSITORY_METADATA_STATE_FILE=$repository_metadata_state
    export MOGUET_TEST_PACMAN_CONF_REPOSITORY_LIST=core
    unset MOGUET_TEST_PACMAN_Q_OUTPUT
    unset MOGUET_TEST_PACMAN_Q_EXIT_CODE
    unset MOGUET_TEST_PACMAN_QM_OUTPUT
    unset MOGUET_TEST_GIT_REMOTE_URL
    unset MOGUET_TEST_GIT_CLONE_EXIT_CODE
    unset MOGUET_TEST_GIT_CLONE_SYMLINK_TARGET
    unset MOGUET_TEST_GIT_CLONE_FIXTURE_DIR
    unset MOGUET_TEST_GIT_SYMBOLIC_REF
    unset MOGUET_TEST_GIT_SYMBOLIC_REF_EXIT_CODE
    unset MOGUET_TEST_GIT_MAIN_REF_EXIT_CODE
    unset MOGUET_TEST_GIT_MASTER_REF_EXIT_CODE
    unset MOGUET_TEST_GIT_DIFF_QUIET_EXIT_CODE
    unset MOGUET_TEST_GIT_DIFF_NAME_ONLY_EXIT_CODE
    unset MOGUET_TEST_GIT_DIFF_COLOR_EXIT_CODE
    unset MOGUET_TEST_GIT_CHANGED_FILES
    unset MOGUET_TEST_VERCMP_OUTPUT
    unset MOGUET_TEST_VERCMP_EXIT_CODE
    unset EDITOR
    unset VISUAL
    unset MOGUET_TEST_CONFIG_FILE
    unset MOGUET_TEST_EDITOR_ARGV_LOG
    unset MOGUET_TEST_EDITOR_EXIT_CODE
    unset MOGUET_TEST_EDITOR_REPLACE_TARGET
    unset MOGUET_TEST_EDITOR_REMOVE_TARGET
    unset MOGUET_TEST_EDITOR_SYMLINK_TARGET
    unset MOGUET_TEST_APP_CONFIG_CASE
    unset MOGUET_TEST_PACKAGE_METADATA_INITIALIZE_FAILURE
    unset MOGUET_TEST_PACKAGE_METADATA_INITIALIZE_FAILURE_AT
    unset MOGUET_TEST_PACKAGE_METADATA_QUERY_FAILURE_PACKAGE
    unset MOGUET_TEST_PACKAGE_METADATA_QUERY_FAILURE_AT
    unset MOGUET_TEST_PACKAGE_METADATA_UNKNOWN_REASON_PACKAGE
    unset MOGUET_TEST_PACKAGE_METADATA_PACMAN_CONF_EXIT_CODE
    unset MOGUET_TEST_PACKAGE_METADATA_PACMAN_CONF_FAILURE_AT
    unset MOGUET_TEST_MAKEPKG_PACKAGE_METADATA_STATE_AFTER_SUCCESS_FILE
    unset MOGUET_TEST_MAKEPKG_ARTIFACT_IDENTITIES
    unset MOGUET_TEST_MAKEPKG_ENV_LOG
    unset MOGUET_TEST_MAKEPKG_ENV_KEYS
    unset MOGUET_TEST_MAKEPKG_ARGV_LOG
    unset MOGUET_TEST_MAKEPKG_PACKAGELIST_EXIT_CODE
    unset MOGUET_TEST_MAKEPKG_PACKAGELIST_OUTPUT_FILE
    unset MOGUET_TEST_MAKEPKG_SOURCE_PREFERENCE_COLLISION
}

create_existing_checkout() {
    mkdir -p "$checkout_dir/.git"
    printf 'pkgname=clean-root\npkgver=1\npkgrel=1\n' > "$checkout_dir/PKGBUILD"
    printf '%s\n' "$official_url" > "$checkout_dir/.git/.moguet-test-remote-url"
}

prepare_upgrade_case() {
    create_existing_checkout
    mkdir -p "$source_preference_dir"
    chmod 0700 "$source_preference_dir"
    : > "$source_preference_dir/clean-root"
    chmod 0600 "$source_preference_dir/clean-root"
    printf 'clean-root 1.0-1\n' > "$package_metadata_state"
    export MOGUET_TEST_PACMAN_Q_OUTPUT='clean-root 1.0-1'
}

write_srcinfo() {
    version=$1
    release=$2
    {
        printf 'pkgbase = clean-root\n'
        printf 'pkgver = %s\n' "$version"
        printf 'pkgrel = %s\n' "$release"
        if [ "$#" -ge 3 ]; then
            printf 'epoch = %s\n' "$3"
        fi
    } > "$checkout_dir/.SRCINFO"
}

run_ok() {
    : > "$command_log"
    if ! "$test_runner" "$@" </dev/null > "$output_file" 2>&1; then
        echo "expected command to succeed: $*" >&2
        sed -n '1,240p' "$output_file" >&2
        cat "$command_log" >&2
        exit 1
    fi
}

run_fail() {
    : > "$command_log"
    if ! validation_expect_status source-build-business-failure 1 \
        "$output_file" "$output_file" "$test_runner" "$@" </dev/null; then
        sed -n '1,240p' "$output_file" >&2
        cat "$command_log" >&2
        exit 1
    fi
}

run_upgrade_ok() {
    : > "$command_log"
    if ! PATH=$upgrade_metadata_path "$upgrade_metadata_test_runner" "$@" </dev/null > "$output_file" 2>&1; then
        echo "expected upgrade metadata command to succeed: $*" >&2
        sed -n '1,240p' "$output_file" >&2
        cat "$command_log" >&2
        exit 1
    fi
    # POLICY(#152): upgrade characterization全体でlegacy installed-version queryを禁止する。
    assert_command_prefix_absent "pacman -Q "
}

run_tty_ok() {
    answers=$1
    shift
    : > "$command_log"
    if ! printf '%b' "$answers" |
        script -qec "$test_runner $*" /dev/null > "$output_file" 2>&1; then
        echo "expected interactive command to succeed: $*" >&2
        sed -n '1,240p' "$output_file" >&2
        cat "$command_log" >&2
        exit 1
    fi
}

run_tty_fail() {
    answers=$1
    shift
    : > "$command_log"
    tty_input=$case_dir/source-build-tty.input
    printf '%b' "$answers" >"$tty_input"
    if script -qec "$test_runner $*" /dev/null \
        <"$tty_input" >"$output_file" 2>&1; then
        tty_status=0
    else
        tty_status=$?
    fi
    if ! validation_assert_status source-build-tty-failure 1 \
        "$tty_status" "$output_file" "$output_file" \
        script -qec "$test_runner $*" /dev/null; then
        sed -n '1,240p' "$output_file" >&2
        cat "$command_log" >&2
        exit 1
    fi
}

run_upgrade_tty_ok() {
    answers=$1
    shift
    : > "$command_log"
    if ! printf '%b' "$answers" |
        PATH=$upgrade_metadata_path script -qec "$upgrade_metadata_test_runner $*" /dev/null > "$output_file" 2>&1; then
        echo "expected interactive upgrade metadata command to succeed: $*" >&2
        sed -n '1,240p' "$output_file" >&2
        cat "$command_log" >&2
        exit 1
    fi
    assert_command_prefix_absent "pacman -Q "
}

run_upgrade_tty_fail() {
    answers=$1
    shift
    : > "$command_log"
    tty_input=$case_dir/source-upgrade-tty.input
    printf '%b' "$answers" >"$tty_input"
    if PATH=$upgrade_metadata_path \
        script -qec "$upgrade_metadata_test_runner $*" /dev/null \
        <"$tty_input" >"$output_file" 2>&1; then
        tty_status=0
    else
        tty_status=$?
    fi
    if ! validation_assert_status source-upgrade-tty-failure 1 \
        "$tty_status" "$output_file" "$output_file" \
        script -qec "$upgrade_metadata_test_runner $*" /dev/null; then
        sed -n '1,240p' "$output_file" >&2
        cat "$command_log" >&2
        exit 1
    fi
    assert_command_prefix_absent "pacman -Q "
}

run_config_tty_ok() {
    answers=$1
    shift
    : > "$command_log"
    if ! printf '%b' "$answers" |
        script -qec "$config_test_runner $*" /dev/null > "$output_file" 2>&1; then
        echo "expected config-aware interactive command to succeed: $*" >&2
        sed -n '1,240p' "$output_file" >&2
        cat "$command_log" >&2
        exit 1
    fi
}

run_config_tty_fail() {
    answers=$1
    shift
    : > "$command_log"
    tty_input=$case_dir/config-tty.input
    printf '%b' "$answers" >"$tty_input"
    if script -qec "$config_test_runner $*" /dev/null \
        <"$tty_input" >"$output_file" 2>&1; then
        tty_status=0
    else
        tty_status=$?
    fi
    if ! validation_assert_status source-build-config-tty-failure 1 \
        "$tty_status" "$output_file" "$output_file" \
        script -qec "$config_test_runner $*" /dev/null; then
        sed -n '1,240p' "$output_file" >&2
        cat "$command_log" >&2
        exit 1
    fi
}

assert_contains() {
    pattern=$1
    file=$2
    if ! grep -F -- "$pattern" "$file" >/dev/null; then
        echo "missing expected output: $pattern" >&2
        sed -n '1,240p' "$file" >&2
        exit 1
    fi
}

assert_not_contains() {
    pattern=$1
    file=$2
    if grep -F -- "$pattern" "$file" >/dev/null; then
        echo "unexpected output: $pattern" >&2
        sed -n '1,240p' "$file" >&2
        exit 1
    fi
}

assert_command() {
    expected=$1
    if ! grep -Fx -- "$expected" "$command_log" >/dev/null; then
        echo "missing expected command: $expected" >&2
        cat "$command_log" >&2
        exit 1
    fi
}

assert_command_absent() {
    unexpected=$1
    if grep -Fx -- "$unexpected" "$command_log" >/dev/null; then
        echo "unexpected command: $unexpected" >&2
        cat "$command_log" >&2
        exit 1
    fi
}

assert_command_count() {
    expected=$1
    expected_count=$2
    actual_count=$(validation_grep_count -Fxc -- "$expected" "$command_log")
    if [ "$actual_count" -ne "$expected_count" ]; then
        echo "unexpected command count for: $expected" >&2
        echo "expected $expected_count, got $actual_count" >&2
        cat "$command_log" >&2
        exit 1
    fi
}

assert_command_content_count() {
    expected_content=$1
    expected_count=$2
    actual_count=$(validation_grep_count -Fc -- "$expected_content" "$command_log")
    if [ "$actual_count" -ne "$expected_count" ]; then
        echo "unexpected command content count for: $expected_content" >&2
        echo "expected $expected_count, got $actual_count" >&2
        cat "$command_log" >&2
        exit 1
    fi
}

assert_file_line_count() {
    expected_line=$1
    expected_count=$2
    file=$3
    actual_count=$(validation_grep_count -Fxc -- "$expected_line" "$file")
    if [ "$actual_count" -ne "$expected_count" ]; then
        echo "unexpected line count for: $expected_line" >&2
        echo "expected $expected_count, got $actual_count" >&2
        cat "$file" >&2
        exit 1
    fi
}

assert_single_selected_install() {
    selected_fragment=$1
    rejected_first_fragment=$2
    rejected_second_fragment=$3
    assert_command_content_count "sudo pacman -U" 1
    install_command=$(grep -F -- "sudo pacman -U" "$command_log" | sed -n '1p')
    case $install_command in
        *"$selected_fragment"*) ;;
        *)
            echo "selected artifact is missing from the install transaction: $selected_fragment" >&2
            cat "$command_log" >&2
            exit 1
            ;;
    esac
    case $install_command in
        *"$rejected_first_fragment"*|*"$rejected_second_fragment"*)
            echo "unselected artifact leaked into the install transaction" >&2
            echo "$install_command" >&2
            exit 1
            ;;
    esac
    case " $install_command " in
        *" --needed "*)
            echo "standalone repository install unexpectedly used --needed" >&2
            echo "$install_command" >&2
            exit 1
            ;;
    esac
}

assert_command_prefix_absent() {
    unexpected=$1
    if grep -F -- "$unexpected" "$command_log" >/dev/null; then
        echo "unexpected command content: $unexpected" >&2
        cat "$command_log" >&2
        exit 1
    fi
}

assert_command_before() {
    first=$1
    second=$2
    first_line=$(grep -nFx -- "$first" "$command_log" | sed -n '1s/:.*//p')
    second_line=$(grep -nFx -- "$second" "$command_log" | sed -n '1s/:.*//p')
    if [ -z "$first_line" ] || [ -z "$second_line" ] || [ "$first_line" -ge "$second_line" ]; then
        echo "unexpected command order: $first -> $second" >&2
        cat "$command_log" >&2
        exit 1
    fi
}

assert_command_occurrence_before() {
    first=$1
    first_occurrence=$2
    second=$3
    second_occurrence=$4
    first_line=$(grep -nFx -- "$first" "$command_log" | sed -n "${first_occurrence}s/:.*//p")
    second_line=$(grep -nFx -- "$second" "$command_log" | sed -n "${second_occurrence}s/:.*//p")
    if [ -z "$first_line" ] || [ -z "$second_line" ] || [ "$first_line" -ge "$second_line" ]; then
        echo "unexpected command order: $first (#$first_occurrence) -> $second (#$second_occurrence)" >&2
        cat "$command_log" >&2
        exit 1
    fi
}

assert_output_before() {
    first=$1
    second=$2
    file=$3
    first_line=$(grep -nF -- "$first" "$file" | sed -n '1s/:.*//p')
    second_line=$(grep -nF -- "$second" "$file" | sed -n '1s/:.*//p')
    if [ -z "$first_line" ] || [ -z "$second_line" ] ||
       [ "$first_line" -ge "$second_line" ]; then
        echo "unexpected output order: $first -> $second" >&2
        sed -n '1,260p' "$file" >&2
        exit 1
    fi
}

assert_editor_argv_log() {
    expected=$1
    expected_file=$case_dir/expected-editor-argv.log
    printf '%s\n' "$expected" > "$expected_file"
    if ! cmp "$expected_file" "$editor_argv_log" >/dev/null 2>&1; then
        echo "unexpected editor argv log" >&2
        echo "expected:" >&2
        sed -n '1,240p' "$expected_file" >&2
        echo "actual:" >&2
        sed -n '1,240p' "$editor_argv_log" >&2
        exit 1
    fi
}

assert_makepkg_argv_log() {
    actual_file=$1
    expected=$2
    normalized_file=$case_dir/normalized-makepkg-argv.log
    expected_file=$case_dir/expected-makepkg-argv.log
    sed 's#^\(arg\[[0-9][0-9]*\]=<PKGDEST=\).*>$#\1<owned>>#' \
        "$actual_file" > "$normalized_file"
    printf '%s\n' "$expected" > "$expected_file"
    if ! cmp "$expected_file" "$normalized_file" >/dev/null 2>&1; then
        echo "unexpected makepkg argv log" >&2
        echo "expected:" >&2
        sed -n '1,240p' "$expected_file" >&2
        echo "actual:" >&2
        sed -n '1,240p' "$normalized_file" >&2
        exit 1
    fi
}

assert_checkout_retained() {
    if [ ! -d "$checkout_dir/.git" ] || [ -L "$checkout_dir/.git" ] ||
       [ ! -f "$checkout_dir/PKGBUILD" ] || [ -L "$checkout_dir/PKGBUILD" ]; then
        echo "validated checkout was not retained: $checkout_dir" >&2
        exit 1
    fi
}

# P0-1: origin/HEAD takes precedence, followed by main and then master.
setup_case branch-origin-head
create_existing_checkout
export MOGUET_TEST_GIT_SYMBOLIC_REF=origin/trunk
run_ok --noedit --nodiff build clean-root
assert_contains "Detected branch: trunk" "$output_file"
assert_command "git reset --hard origin/trunk"

setup_case branch-main
create_existing_checkout
run_ok --noedit --nodiff build clean-root
assert_contains "Detected branch: main" "$output_file"
assert_command "git show-ref --verify --quiet refs/remotes/origin/main"
assert_command "git reset --hard origin/main"

setup_case branch-master
create_existing_checkout
export MOGUET_TEST_GIT_MAIN_REF_EXIT_CODE=1
run_ok --noedit --nodiff build clean-root
assert_contains "Detected branch: master" "$output_file"
assert_command "git show-ref --verify --quiet refs/remotes/origin/main"
assert_command "git show-ref --verify --quiet refs/remotes/origin/master"
assert_command "git reset --hard origin/master"

# Issue #362: plain remote build never opens the preference, even when the
# saved entry is unsafe. One-off empty assignments keep Forward semantics.
setup_case build-preference-default-zero-read
create_existing_checkout
mkdir -p "$source_preference_dir"
chmod 0700 "$source_preference_dir"
ln -s "$case_dir/missing-entry" "$source_preference_dir/clean-root"
makepkg_argv_log=$case_dir/makepkg-argv.log
: > "$makepkg_argv_log"
export MOGUET_TEST_MAKEPKG_ARGV_LOG=$makepkg_argv_log
run_ok --noedit --nodiff build clean-root LOCAL_EMPTY=
assert_not_contains "Loading custom build flags" "$output_file"
assert_file_line_count 'arg[1]=<LOCAL_EMPTY=>' 2 "$makepkg_argv_log"

setup_case build-preference-unregistered
run_fail --noedit --nodiff build clean-root --use-preference
assert_contains \
    "No saved source-build preference is registered for clean-root." \
    "$output_file"
if [ -s "$command_log" ] || [ -e "$case_dir/xdg-state/moguet" ]; then
    echo "unregistered preference reached external command or state mutation" >&2
    exit 1
fi

setup_case build-preference-valid-empty
create_existing_checkout
mkdir -p "$source_preference_dir"
chmod 0700 "$source_preference_dir"
: > "$source_preference_dir/clean-root"
chmod 0600 "$source_preference_dir/clean-root"
run_ok --noedit --nodiff build clean-root --use-preference
assert_contains "Loading custom build flags from" "$output_file"
assert_command "makepkg -sc"

setup_case build-preference-ordered-assignments
create_existing_checkout
mkdir -p "$source_preference_dir"
chmod 0700 "$source_preference_dir"
printf 'PREF_ORDER=first\nPREF_ORDER=second\nPREF_EMPTY=\n' \
    > "$source_preference_dir/clean-root"
chmod 0600 "$source_preference_dir/clean-root"
makepkg_argv_log=$case_dir/makepkg-argv.log
: > "$makepkg_argv_log"
export MOGUET_TEST_MAKEPKG_ARGV_LOG=$makepkg_argv_log
run_ok --noedit --nodiff build clean-root --use-preference
assert_makepkg_argv_log "$makepkg_argv_log" 'argv-begin
arg[0]=<--packagelist>
arg[1]=<PREF_ORDER=first>
arg[2]=<PREF_ORDER=second>
arg[3]=<PKGDEST=<owned>>
argv-end
argv-begin
arg[0]=<-sc>
arg[1]=<PREF_ORDER=first>
arg[2]=<PREF_ORDER=second>
arg[3]=<PKGDEST=<owned>>
argv-end'
unset MOGUET_TEST_MAKEPKG_ARGV_LOG

setup_case build-preference-cumulative
create_existing_checkout
run_ok add-src clean-root FIRST=one later FIRST=two 'REF=$FIRST' 'EMPTY=$MISSING'
printf '%s\n' FIRST=two 'REF=$FIRST' 'EMPTY=$MISSING' > "$case_dir/later.expected"
cmp "$case_dir/later.expected" "$source_preference_dir/later"
makepkg_argv_log=$case_dir/makepkg-argv.log
: > "$makepkg_argv_log"
export MOGUET_TEST_MAKEPKG_ARGV_LOG=$makepkg_argv_log
run_ok --noedit --nodiff build clean-root --use-preference
assert_makepkg_argv_log "$makepkg_argv_log" 'argv-begin
arg[0]=<--packagelist>
arg[1]=<FIRST=one>
arg[2]=<FIRST=two>
arg[3]=<REF=two>
arg[4]=<PKGDEST=<owned>>
argv-end
argv-begin
arg[0]=<-sc>
arg[1]=<FIRST=one>
arg[2]=<FIRST=two>
arg[3]=<REF=two>
arg[4]=<PKGDEST=<owned>>
argv-end'
unset MOGUET_TEST_MAKEPKG_ARGV_LOG

setup_case build-preference-unsafe-symlink
mkdir -p "$source_preference_dir"
chmod 0700 "$source_preference_dir"
ln -s "$case_dir/missing-entry" "$source_preference_dir/clean-root"
run_fail --noedit --nodiff build clean-root --use-preference
assert_contains "Source preference entry is not a regular file" "$output_file"
if [ -s "$command_log" ] || [ -e "$case_dir/xdg-state/moguet" ]; then
    echo "unsafe preference reached external command or state mutation" >&2
    exit 1
fi

setup_case build-preference-raw-pkgdest
mkdir -p "$source_preference_dir"
chmod 0700 "$source_preference_dir"
printf 'PKGDEST=/tmp/unclaimed\n' > "$source_preference_dir/clean-root"
chmod 0600 "$source_preference_dir/clean-root"
run_fail --noedit --nodiff build clean-root --use-preference
assert_contains "PKGDEST" "$output_file"
assert_command_prefix_absent "makepkg "

# Issue #664: explicit producer -> atomic save -> existing consumer reuse.
setup_case build-one-off-noconfirm-no-save
run_ok --noedit --nodiff --noconfirm build clean-root CFLAGS=-O3 FOO=
if [ -e "$source_preference_dir" ]; then
    echo "plain build implicitly saved a preference" >&2
    exit 1
fi

setup_case build-save-preference-and-reuse
makepkg_argv_log=$case_dir/makepkg-argv.log
: > "$makepkg_argv_log"
export MOGUET_TEST_MAKEPKG_ARGV_LOG=$makepkg_argv_log
run_ok --noedit --nodiff --noconfirm build clean-root \
    CFLAGS=-O1 CFLAGS=-O3 'CUSTOM=two words # literal' FOO= --save-preference
assert_contains "Saved source-build preference for clean-root." "$output_file"
assert_file_line_count 'arg[4]=<FOO=>' 1 "$makepkg_argv_log"
assert_file_line_count 'arg[5]=<FOO=>' 1 "$makepkg_argv_log"
printf 'CFLAGS="-O1"\nCFLAGS="-O3"\nCUSTOM="two words # literal"\nFOO=""\n' > "$case_dir/expected-preference"
cmp "$case_dir/expected-preference" "$source_preference_dir/clean-root"
: > "$makepkg_argv_log"
run_ok --noedit --nodiff --noconfirm build clean-root --use-preference
assert_contains "Loading custom build flags from" "$output_file"
assert_file_line_count 'arg[1]=<CFLAGS=-O1>' 1 "$makepkg_argv_log"
assert_file_line_count 'arg[2]=<CFLAGS=-O3>' 1 "$makepkg_argv_log"
assert_file_line_count 'arg[3]=<CUSTOM=two words # literal>' 1 "$makepkg_argv_log"
assert_file_line_count 'arg[2]=<CFLAGS=-O1>' 1 "$makepkg_argv_log"
assert_file_line_count 'arg[3]=<CFLAGS=-O3>' 1 "$makepkg_argv_log"
assert_file_line_count 'arg[4]=<CUSTOM=two words # literal>' 1 "$makepkg_argv_log"
assert_not_contains '<FOO=>' "$makepkg_argv_log"
cmp "$case_dir/expected-preference" "$source_preference_dir/clean-root"

# A save-only representability guard must not narrow plain one-off values.
special_case_index=0
for special_value in 'literal $HOME' 'literal ${HOME}' '"#'"'"'#"#' "$(printf 'first\nSECOND=injected')"; do
    special_case_index=$((special_case_index + 1))
    setup_case "build-save-special-$special_case_index"
    run_fail build clean-root "CUSTOM=$special_value" --save-preference
    assert_contains "Cannot save environment assignment CUSTOM exactly" "$output_file"
    if [ -s "$command_log" ] || [ -e "$XDG_STATE_HOME/moguet" ] || [ -e "$source_preference_dir" ]; then
        echo "nonrepresentable preference reached external command or filesystem mutation" >&2
        exit 1
    fi
    run_ok --noedit --nodiff --noconfirm build clean-root "CUSTOM=$special_value"
    if [ -e "$source_preference_dir" ]; then
        echo "plain special-value build saved a preference" >&2
        exit 1
    fi
done

setup_case build-save-existing-preference
mkdir -p "$source_preference_dir"
chmod 700 "$XDG_CONFIG_HOME/moguet" "$source_preference_dir"
printf 'ORIGINAL=keep-bytes\n' > "$source_preference_dir/clean-root"
chmod 600 "$source_preference_dir/clean-root"
cp "$source_preference_dir/clean-root" "$case_dir/expected-preference"
run_fail --noconfirm build clean-root CFLAGS=-O3 --save-preference
assert_contains "use edit-src clean-root to edit it" "$output_file"
cmp "$case_dir/expected-preference" "$source_preference_dir/clean-root"
if [ -s "$command_log" ] || [ -e "$XDG_STATE_HOME/moguet" ]; then
    echo "existing preference reached build or state mutation" >&2
    exit 1
fi

setup_case build-save-concurrent-preference
export MOGUET_TEST_MAKEPKG_SOURCE_PREFERENCE_COLLISION=1
run_fail --noedit --nodiff --noconfirm build clean-root CFLAGS=-O3 --save-preference
assert_contains "Build/install succeeded, but source preference promotion failed:" "$output_file"
assert_contains "use edit-src clean-root" "$output_file"
printf 'COMPETING=keep-original\n' > "$case_dir/expected-preference"
cmp "$case_dir/expected-preference" "$source_preference_dir/clean-root"
assert_command_content_count 'sudo pacman -U' 1

for save_failure in build artifact install-preparation install; do
    setup_case "build-save-$save_failure-failure"
    case $save_failure in
        build) export MOGUET_TEST_MAKEPKG_EXIT_CODE=42 MOGUET_TEST_MAKEPKG_PACKAGELIST_EXIT_CODE=0 ;;
        artifact) export MOGUET_TEST_MAKEPKG_ARTIFACT_IDENTITIES='clean-root|wrong-child|1.0-1' ;;
        install-preparation) export MOGUET_TEST_PACKAGE_METADATA_QUERY_FAILURE_AT=1 ;;
        install) export MOGUET_TEST_SUDO_EXIT_CODE=9 ;;
    esac
    run_fail --noedit --nodiff --noconfirm build clean-root CFLAGS=-O3 --save-preference
    assert_not_contains "Saved source-build preference" "$output_file"
    if [ "$save_failure" = install-preparation ]; then
        assert_command "makepkg -sc --noconfirm"
        assert_contains "Build outcome for PackageBase clean-root: succeeded." "$output_file"
        assert_contains "Install outcome for PackageBase clean-root: failed." "$output_file"
        assert_command_prefix_absent "sudo pacman -U"
    fi
    if [ -e "$source_preference_dir/clean-root" ]; then
        echo "$save_failure failure created a source preference" >&2
        exit 1
    fi
done

# Issue #406 Slice 3: standalone repository builds always use the
# PackageBase-set lifecycle and install only the archive-selected child.
setup_case repository-packagebase-set-selected-only
makepkg_env_log=$case_dir/makepkg-environment.log
makepkg_argv_log=$case_dir/makepkg-argv.log
: > "$makepkg_env_log"
: > "$makepkg_argv_log"
export MOGUET_TEST_MAKEPKG_ENV_LOG=$makepkg_env_log
export MOGUET_TEST_MAKEPKG_ENV_KEYS='SLICE3_FLAGS SLICE3_EMPTY'
export MOGUET_TEST_MAKEPKG_ARGV_LOG=$makepkg_argv_log
export MOGUET_TEST_MAKEPKG_ARTIFACT_IDENTITIES='clean-root|clean-root-sibling|2.0-1
clean-root|clean-root|1.1-1
clean-root|clean-root-debug|1.1-1'
run_ok --noedit --nodiff build clean-root SLICE3_FLAGS=-O1 SLICE3_EMPTY=
assert_command "makepkg --packagelist"
assert_command "makepkg -sc"
assert_command_content_count "pacman -Qp --color never" 3
assert_contains "clean-root-sibling-2.0-1-x86_64.pkg.tar.zst" "$command_log"
assert_contains "clean-root-1.1-1-x86_64.pkg.tar.zst" "$command_log"
assert_contains "clean-root-debug-1.1-1-x86_64.pkg.tar.zst" "$command_log"
assert_single_selected_install \
    "clean-root-1.1-1-x86_64.pkg.tar.zst" \
    "clean-root-sibling-2.0-1-x86_64.pkg.tar.zst" \
    "clean-root-debug-1.1-1-x86_64.pkg.tar.zst"
assert_file_line_count 'env[SLICE3_FLAGS]=<-O1>' 2 "$makepkg_env_log"
assert_file_line_count 'env[SLICE3_EMPTY]=<>' 2 "$makepkg_env_log"
assert_makepkg_argv_log "$makepkg_argv_log" 'argv-begin
arg[0]=<--packagelist>
arg[1]=<SLICE3_FLAGS=-O1>
arg[2]=<SLICE3_EMPTY=>
arg[3]=<PKGDEST=<owned>>
argv-end
argv-begin
arg[0]=<-sc>
arg[1]=<SLICE3_FLAGS=-O1>
arg[2]=<SLICE3_EMPTY=>
arg[3]=<PKGDEST=<owned>>
argv-end'
assert_not_contains "Building AUR PackageBase" "$output_file"
assert_contains "PackageBase result: clean-root" "$output_file"
assert_contains \
    "  required child: clean-root -> clean-root 1.1-1 (explicit): installed" \
    "$output_file"
assert_output_before \
    "  produced artifact: clean-root-sibling 2.0-1 (not selected; not installed)" \
    "  produced artifact: clean-root-debug 1.1-1 (not selected; not installed)" \
    "$output_file"

# Declining the optional display allows reset. A requested display must succeed.
for route in build upgrade; do
    for status in 128 130 127 signal; do
        setup_case "failed-diff-$route-$status"
        export MOGUET_TEST_GIT_DIFF_QUIET_EXIT_CODE=1
        export MOGUET_TEST_GIT_DIFF_COLOR_EXIT_CODE=$status
        if [ "$route" = build ]; then
            create_existing_checkout
            run_tty_fail 'y\n' --noedit build clean-root
        else
            prepare_upgrade_case
            write_srcinfo 2 1
            run_upgrade_tty_fail 'y\n' --noedit upgrade
            assert_command "sudo pacman -Syu"
        fi
        assert_command "git fetch origin"
        assert_command "git diff HEAD..origin/main --color=always"
        assert_contains "Failed to display the requested Git diff for clean-root" "$output_file"
        assert_not_contains "Cancelled:" "$output_file"
        assert_command_prefix_absent "git reset "
        assert_command_prefix_absent "makepkg "
        assert_command_prefix_absent "sudo pacman -U"
    done
done

setup_case changed-diff-default-no
create_existing_checkout
export MOGUET_TEST_GIT_DIFF_QUIET_EXIT_CODE=1
run_tty_ok '\n' --noedit build clean-root
assert_command_absent "git diff HEAD..origin/main --color=always"
assert_command "git reset --hard origin/main"

setup_case changed-diff-yes
create_existing_checkout
export MOGUET_TEST_GIT_DIFF_QUIET_EXIT_CODE=1
export MOGUET_TEST_GIT_CHANGED_FILES='PKGBUILD\nclean-root.install\n'
run_tty_ok 'y\n' --noedit build clean-root
assert_contains "Update diff range: HEAD..origin/main (existing cache repository)." "$output_file"
assert_contains "Review-sensitive file changes: PKGBUILD, clean-root.install" "$output_file"
assert_contains "Updates were detected in the existing cache repository. View the Git diff?" "$output_file"
assert_command "git diff HEAD..origin/main --color=always"
assert_command "git reset --hard origin/main"
assert_command_before "git diff HEAD..origin/main --color=always" "git reset --hard origin/main"

setup_case changed-diff-no
create_existing_checkout
export MOGUET_TEST_GIT_DIFF_QUIET_EXIT_CODE=1
export MOGUET_TEST_GIT_CHANGED_FILES='PKGBUILD\n'
run_tty_ok 'n\n' --noedit build clean-root
assert_contains "Update diff range: HEAD..origin/main (existing cache repository)." "$output_file"
assert_contains "Updates were detected in the existing cache repository. View the Git diff?" "$output_file"
assert_command_absent "git diff HEAD..origin/main --color=always"
assert_command "git reset --hard origin/main"

setup_case changed-diff-cancel
create_existing_checkout
export MOGUET_TEST_GIT_DIFF_QUIET_EXIT_CODE=1
export MOGUET_TEST_GIT_CHANGED_FILES='PKGBUILD\n'
run_tty_fail 'q\n' --noedit build clean-root CFLAGS=-O3 --save-preference
assert_contains "Cancelled:" "$output_file"
assert_not_contains "Build Error:" "$output_file"
assert_command "git fetch origin"
assert_command_absent "git diff HEAD..origin/main --color=always"
assert_command_absent "git reset --hard origin/main"
assert_command_prefix_absent "makepkg "
assert_not_contains "Saved source-build preference" "$output_file"
if [ -e "$source_preference_dir/clean-root" ]; then
    echo "cancelled source preparation promoted a preference" >&2
    exit 1
fi

setup_case changed-diff-nodiff
create_existing_checkout
export MOGUET_TEST_GIT_DIFF_QUIET_EXIT_CODE=1
export MOGUET_TEST_GIT_CHANGED_FILES='PKGBUILD\n'
run_ok --noedit --nodiff build clean-root
assert_not_contains "Update diff range:" "$output_file"
assert_not_contains "Updates were detected in the existing cache repository. View the Git diff?" "$output_file"
assert_command_prefix_absent "git diff "
assert_command "git reset --hard origin/main"

# Optional build-mode No/default keeps the existing continuation branch;
# q-family cancellation stops after checkout update and before makepkg.
setup_case clean-build-prompt-no-continues
create_existing_checkout
mkdir -p "$checkout_dir/src"
run_tty_ok 'n\n' --noedit --nodiff build clean-root
assert_command "git reset --hard origin/main"
assert_command "makepkg --packagelist"
assert_not_contains "Cancelled:" "$output_file"

setup_case clean-build-prompt-default-no-continues
create_existing_checkout
mkdir -p "$checkout_dir/src"
run_tty_ok '\n' --noedit --nodiff build clean-root
assert_command "git reset --hard origin/main"
assert_command "makepkg --packagelist"
assert_not_contains "Cancelled:" "$output_file"

setup_case clean-build-prompt-cancel-stops
create_existing_checkout
mkdir -p "$checkout_dir/src"
run_tty_fail 'cancel\n' --noedit --nodiff build clean-root
assert_contains "Cancelled:" "$output_file"
assert_not_contains "Build Error:" "$output_file"
assert_command "git reset --hard origin/main"
assert_command_prefix_absent "makepkg "

# P0-3: only_if_updated runs after fetch/reset and preserves all unknown-status branches.
setup_case update-newer
prepare_upgrade_case
write_srcinfo 2.0 1
export MOGUET_TEST_VERCMP_OUTPUT=1
run_upgrade_ok --noedit --nodiff upgrade
assert_command_count "pacman-conf --verbose RootDir DBPath" 2
assert_command_count "pacman-conf --repo-list" 1
assert_command_count "alpm initialize" 4
assert_command_count "alpm sync-register core" 1
assert_command_count "alpm sync-valid core" 1
assert_command_count "alpm sync-cache core" 1
assert_command_count "alpm sync-query core/clean-root" 1
assert_command_count "alpm query clean-root" 3
assert_command_count "alpm release" 4
assert_command "sudo pacman -Syu"
assert_command_absent "pacman -Si clean-root"
assert_command "git fetch origin"
assert_command "git reset --hard origin/main"
assert_command_absent "pacman -Q clean-root"
assert_command "vercmp 2.0-1 1.0-1"
assert_command "makepkg --packagelist"
assert_command "makepkg -sc"
assert_command_occurrence_before "pacman-conf --verbose RootDir DBPath" 1 "pacman-conf --repo-list" 1
assert_command_occurrence_before "pacman-conf --repo-list" 1 "alpm sync-query core/clean-root" 1
assert_command_occurrence_before "alpm sync-query core/clean-root" 1 "alpm release" 1
assert_command_occurrence_before "alpm release" 1 "pacman-conf --verbose RootDir DBPath" 2
assert_command_occurrence_before "pacman-conf --verbose RootDir DBPath" 2 "alpm query clean-root" 1
assert_command_occurrence_before "alpm query clean-root" 1 "alpm release" 2
assert_command_occurrence_before "alpm release" 2 "sudo pacman -Syu" 1
assert_command_occurrence_before "sudo pacman -Syu" 1 "alpm query clean-root" 2
assert_command_occurrence_before "alpm query clean-root" 2 "alpm release" 3
assert_command_occurrence_before "alpm release" 3 "git fetch origin" 1
assert_command_before "git reset --hard origin/main" "vercmp 2.0-1 1.0-1"
assert_command_before "vercmp 2.0-1 1.0-1" "makepkg --packagelist"

setup_case update-up-to-date
prepare_upgrade_case
write_srcinfo 1.0 1
export MOGUET_TEST_VERCMP_OUTPUT=0
run_upgrade_ok --noedit --nodiff upgrade
assert_command "git fetch origin"
assert_command "git reset --hard origin/main"
assert_command "vercmp 1.0-1 1.0-1"
assert_command_absent "pacman -Q clean-root"
assert_contains "clean-root is up to date (1.0-1). Skipping." "$output_file"
assert_command_prefix_absent "makepkg "
assert_command_prefix_absent "moguet-test-editor "

# Issue #547: injected faults validate robustness, not a natural vercmp failure.
setup_case update-older
prepare_upgrade_case
write_srcinfo 0.9 1
export MOGUET_TEST_VERCMP_OUTPUT=-1
run_upgrade_ok --noedit --nodiff --noconfirm upgrade
assert_command "vercmp 0.9-1 1.0-1"
assert_contains "clean-root is up to date (1.0-1). Skipping." "$output_file"
assert_command_prefix_absent "makepkg "

for comparison_output in -1 0 1 -1garbage 0garbage 1garbage 1x '1 2' --1 garbage '' 999999999999999999999999999999; do
    setup_case "update-vercmp-failure-$comparison_output"
    prepare_upgrade_case
    write_srcinfo 2.0 1
    export MOGUET_TEST_VERCMP_OUTPUT="$comparison_output"
    case "$comparison_output" in
        -1|0|1) export MOGUET_TEST_VERCMP_EXIT_CODE=7 ;;
        *) export MOGUET_TEST_VERCMP_EXIT_CODE=0 ;;
    esac
    run_upgrade_ok --noedit --nodiff --noconfirm upgrade
    assert_command "vercmp 2.0-1 1.0-1"
    assert_contains "Skipping clean-root: update status is unknown and --noconfirm is set." "$output_file"
    assert_command_prefix_absent "makepkg "
done

for decision in noninteractive default-no yes; do
    setup_case "update-vercmp-failure-$decision"
    prepare_upgrade_case
    write_srcinfo 2.0 1
    export MOGUET_TEST_VERCMP_OUTPUT=1
    export MOGUET_TEST_VERCMP_EXIT_CODE=7
    case "$decision" in
        noninteractive)
            run_upgrade_ok --noedit --nodiff upgrade
            assert_contains "Skipping clean-root: update status is unknown and stdin is non-interactive." "$output_file"
            ;;
        default-no) run_upgrade_tty_ok '\n' --noedit --nodiff upgrade ;;
        yes) run_upgrade_tty_ok 'y\n' --noedit --nodiff upgrade ;;
    esac
    assert_command "vercmp 2.0-1 1.0-1"
    if [ "$decision" != noninteractive ]; then
        assert_contains "Update status is unknown because .SRCINFO is missing or incomplete. Continue to review/build?" "$output_file"
    fi
    if [ "$decision" = yes ]; then
        assert_command "makepkg -sc"
    else
        assert_command_prefix_absent "makepkg "
    fi
done

# F-537-01: use real vercmp for epoch ordering and preserve zero-epoch output.
setup_case update-zero-epoch
prepare_upgrade_case
write_srcinfo 1.0 1 0
run_upgrade_ok --noedit --nodiff --noconfirm upgrade
assert_command "vercmp 1.0-1 1.0-1"
assert_contains "clean-root is up to date (1.0-1). Skipping." "$output_file"
assert_command_prefix_absent "makepkg "

setup_case update-positive-epoch-newer
prepare_upgrade_case
write_srcinfo 0.9 1.2 1
run_upgrade_ok --noedit --nodiff --noconfirm upgrade
assert_command "vercmp 1:0.9-1.2 1.0-1"
assert_command_count "makepkg -sc --noconfirm" 1

for installed_epoch in 1 2; do
    setup_case "update-positive-epoch-not-newer-$installed_epoch"
    prepare_upgrade_case
    printf 'clean-root %s:1.0-1\n' "$installed_epoch" > "$package_metadata_state"
    write_srcinfo 1.0 1 1
    run_upgrade_ok --noedit --nodiff --noconfirm upgrade
    assert_command "vercmp 1:1.0-1 $installed_epoch:1.0-1"
    assert_contains "clean-root is up to date ($installed_epoch:1.0-1). Skipping." "$output_file"
    assert_command_prefix_absent "makepkg "
done

# An invalid epoch must not become a usable version or authorize a build.
for invalid_epoch in '' -1 1a 1.2 '1 2' '1;false'; do
    setup_case "update-invalid-epoch-$invalid_epoch"
    prepare_upgrade_case
    write_srcinfo 2.0 1 "$invalid_epoch"
    run_upgrade_ok --noedit --nodiff --noconfirm upgrade
    assert_contains "Unable to determine update status from .SRCINFO for clean-root." "$output_file"
    assert_contains "Skipping clean-root: update status is unknown and --noconfirm is set." "$output_file"
    assert_command_prefix_absent "vercmp "
    assert_command_prefix_absent "makepkg "
done

for field in pkgver pkgrel epoch; do
    for values in '1 2' '2 1' '1 1'; do
        setup_case "duplicate-$field-${values% *}-${values#* }"
        prepare_upgrade_case
        write_srcinfo 1 1 1
        sed -i "/$field =/d" "$checkout_dir/.SRCINFO"
        printf '%s = %s\n%s = %s\n' "$field" "${values% *}" "$field" "${values#* }" >> "$checkout_dir/.SRCINFO"
        export MOGUET_TEST_VERCMP_OUTPUT=0
        run_upgrade_ok --noedit --nodiff --noconfirm upgrade
        assert_contains "Skipping clean-root: update status is unknown" "$output_file"
        assert_command_prefix_absent "vercmp "
        assert_command_prefix_absent "makepkg "
    done
done

setup_case update-split-version
prepare_upgrade_case
write_srcinfo 1.0 1
printf 'pkgname = clean-root\npkgname = clean-utils\n' >> "$checkout_dir/.SRCINFO"
export MOGUET_TEST_VERCMP_OUTPUT=0
run_upgrade_ok --noedit --nodiff --noconfirm upgrade
assert_command "vercmp 1.0-1 1.0-1"
assert_command_prefix_absent "makepkg "

setup_case update-duplicate-epoch
prepare_upgrade_case
write_srcinfo 2.0 1 1
printf 'epoch = 2\n' >> "$checkout_dir/.SRCINFO"
run_upgrade_ok --noedit --nodiff --noconfirm upgrade
assert_contains "Skipping clean-root: update status is unknown and --noconfirm is set." "$output_file"
assert_command_prefix_absent "vercmp "
assert_command_prefix_absent "makepkg "

for missing_version_field in pkgver pkgrel; do
    setup_case "update-positive-epoch-missing-$missing_version_field"
    prepare_upgrade_case
    case "$missing_version_field" in
        pkgver) write_srcinfo '' 1 1 ;;
        pkgrel) write_srcinfo 2.0 '' 1 ;;
    esac
    run_upgrade_ok --noedit --nodiff --noconfirm upgrade
    assert_contains "Skipping clean-root: update status is unknown and --noconfirm is set." "$output_file"
    assert_command_prefix_absent "vercmp "
    assert_command_prefix_absent "makepkg "
done

for unsafe_srcinfo_kind in symlink writable directory; do
    setup_case "update-positive-epoch-unsafe-$unsafe_srcinfo_kind"
    prepare_upgrade_case
    write_srcinfo 2.0 1 1
    case "$unsafe_srcinfo_kind" in
        symlink)
            mv "$checkout_dir/.SRCINFO" "$case_dir/unsafe.SRCINFO"
            ln -s "$case_dir/unsafe.SRCINFO" "$checkout_dir/.SRCINFO"
            ;;
        writable) chmod 0666 "$checkout_dir/.SRCINFO" ;;
        directory)
            mv "$checkout_dir/.SRCINFO" "$case_dir/unsafe.SRCINFO"
            mkdir "$checkout_dir/.SRCINFO"
            ;;
    esac
    run_upgrade_ok --noedit --nodiff --noconfirm upgrade
    assert_contains "Skipping clean-root: update status is unknown and --noconfirm is set." "$output_file"
    assert_command_prefix_absent "vercmp "
    assert_command_prefix_absent "makepkg "
done

setup_case update-unknown-noconfirm
prepare_upgrade_case
run_upgrade_ok --noedit --nodiff --noconfirm upgrade
assert_contains "Unable to determine update status from .SRCINFO for clean-root." "$output_file"
assert_contains "Skipping clean-root: update status is unknown and --noconfirm is set." "$output_file"
assert_command "git reset --hard origin/main"
assert_command_absent "pacman -Q clean-root"
assert_command_prefix_absent "makepkg "

setup_case update-unknown-noninteractive
prepare_upgrade_case
run_upgrade_ok --noedit --nodiff upgrade
assert_contains "Unable to determine update status from .SRCINFO for clean-root." "$output_file"
assert_contains "Skipping clean-root: update status is unknown and stdin is non-interactive." "$output_file"
assert_command "git reset --hard origin/main"
assert_command_absent "pacman -Q clean-root"
assert_command_prefix_absent "makepkg "

setup_case update-unknown-interactive-no
prepare_upgrade_case
run_upgrade_tty_ok 'n\n' --noedit --nodiff upgrade
assert_contains "Update status is unknown because .SRCINFO is missing or incomplete. Continue to review/build?" "$output_file"
assert_command "git reset --hard origin/main"
assert_command_absent "pacman -Q clean-root"
assert_command_prefix_absent "makepkg "

setup_case update-unknown-interactive-cancel
prepare_upgrade_case
run_upgrade_tty_fail 'q\n' --noedit --nodiff upgrade
assert_contains "Cancelled:" "$output_file"
assert_not_contains "Build Error:" "$output_file"
assert_command "sudo pacman -Syu"
assert_command "git reset --hard origin/main"
assert_command_absent "pacman -Q clean-root"
assert_command_prefix_absent "makepkg "

setup_case update-unknown-interactive-yes
prepare_upgrade_case
run_upgrade_tty_ok 'y\n' --noedit --nodiff upgrade
assert_contains "Update status is unknown because .SRCINFO is missing or incomplete. Continue to review/build?" "$output_file"
assert_command "git reset --hard origin/main"
assert_command_absent "pacman -Q clean-root"
assert_command "makepkg --packagelist"
assert_command "makepkg -sc"
assert_command_before "git reset --hard origin/main" "makepkg --packagelist"

# P0-4: clone ownership ends after validation; a later makepkg failure keeps the checkout.
setup_case makepkg-failure-retains-checkout
export MOGUET_TEST_MAKEPKG_EXIT_CODE=42
export MOGUET_TEST_MAKEPKG_PACKAGELIST_EXIT_CODE=0
run_fail --noedit --nodiff build clean-root
assert_contains "The build-only makepkg command failed with exit code 42." "$output_file"
assert_command "git clone $official_url clean-root"
assert_command "makepkg --packagelist"
assert_command "makepkg -sc"
assert_command_before "git clone $official_url clean-root" "makepkg --packagelist"
assert_checkout_retained

# Issue #226: EDITOR環境変数の実argv境界を固定する。
for proceed_decline in n no; do
    setup_case "proceed-with-build-$proceed_decline-declined"
    create_existing_checkout
    export MOGUET_TEST_CONFIG_FILE="$config_file"
    export EDITOR='moguet-test-editor'
    run_config_tty_fail "y\n$proceed_decline\n" build clean-root
    assert_contains "Declined:" "$output_file"
    assert_not_contains "Build Error:" "$output_file"
    assert_command "moguet-test-editor ./PKGBUILD"
    assert_command_prefix_absent "makepkg "
done

for proceed_cancel in q cancel; do
    setup_case "proceed-with-build-$proceed_cancel-cancelled"
    create_existing_checkout
    export MOGUET_TEST_CONFIG_FILE="$config_file"
    export EDITOR='moguet-test-editor'
    run_config_tty_fail "y\n$proceed_cancel\n" build clean-root
    assert_contains "Cancelled:" "$output_file"
    assert_not_contains "Build Error:" "$output_file"
    assert_command "moguet-test-editor ./PKGBUILD"
    assert_command_prefix_absent "makepkg "
done

setup_case proceed-with-build-eof-cancelled
create_existing_checkout
export MOGUET_TEST_CONFIG_FILE="$config_file"
export EDITOR='moguet-test-editor'
run_config_tty_fail 'y\n' build clean-root
assert_contains "Cancelled:" "$output_file"
assert_contains "interactive input ended" "$output_file"
assert_not_contains "Build Error:" "$output_file"
assert_command "moguet-test-editor ./PKGBUILD"
assert_command_prefix_absent "makepkg "

setup_case proceed-with-build-default-yes
create_existing_checkout
export MOGUET_TEST_CONFIG_FILE="$config_file"
export EDITOR='moguet-test-editor'
run_config_tty_ok 'y\n\n' build clean-root
assert_command "moguet-test-editor ./PKGBUILD"
assert_command "makepkg --packagelist"
assert_not_contains "Declined:" "$output_file"
assert_not_contains "Cancelled:" "$output_file"

setup_case editor-environment-argv
create_existing_checkout
printf 'post_install() { :; }\n' > "$checkout_dir/-option.install"
export MOGUET_TEST_CONFIG_FILE="$config_file"
export MOGUET_TEST_EDITOR_ARGV_LOG="$editor_argv_log"
export EDITOR='moguet-test-editor --environment-option'
run_config_tty_ok 'y\ny\ny\n' build clean-root FIRST=one SECOND=two --save-preference
assert_command "moguet-test-editor --environment-option ./PKGBUILD"
assert_command "moguet-test-editor --environment-option ./-option.install"
assert_command "makepkg --packagelist"
assert_command "makepkg -sc"
assert_command_before "moguet-test-editor --environment-option ./PKGBUILD" "moguet-test-editor --environment-option ./-option.install"
assert_command_before "moguet-test-editor --environment-option ./-option.install" "makepkg --packagelist"
printf 'FIRST="one"\nSECOND="two"\n' > "$case_dir/expected-preference"
cmp "$case_dir/expected-preference" "$source_preference_dir/clean-root"
assert_editor_argv_log 'argv-begin
arg[0]=<--environment-option>
arg[1]=<./PKGBUILD>
target=<./PKGBUILD>
argv-end
argv-begin
arg[0]=<--environment-option>
arg[1]=<./-option.install>
target=<./-option.install>
argv-end'

setup_case editor-environment-failure
create_existing_checkout
printf 'post_install() { :; }\n' > "$checkout_dir/-option.install"
export MOGUET_TEST_CONFIG_FILE="$config_file"
export MOGUET_TEST_EDITOR_ARGV_LOG="$editor_argv_log"
export EDITOR='moguet-test-editor --environment-option'
export MOGUET_TEST_EDITOR_EXIT_CODE=42
run_config_tty_fail 'y\n' build clean-root
assert_contains "Build Error: PackageBase source checkout or build preparation failed: Editor failed." "$output_file"
assert_not_contains "Edit install script -option.install?" "$output_file"
assert_command "moguet-test-editor --environment-option ./PKGBUILD"
assert_command_absent "moguet-test-editor --environment-option ./-option.install"
assert_command_prefix_absent "makepkg "
assert_checkout_retained
if [ ! -f "$checkout_dir/-option.install" ] || [ -L "$checkout_dir/-option.install" ]; then
    echo "install script was not retained after editor failure: $checkout_dir/-option.install" >&2
    exit 1
fi
assert_editor_argv_log 'argv-begin
arg[0]=<--environment-option>
arg[1]=<./PKGBUILD>
target=<./PKGBUILD>
argv-end'

echo "source-build characterization tests: all checks passed"
