#!/bin/sh
set -eu

install_dir="$HOME/.codex/skills/project-structure/.bin"
bundle=${ERGASIS_APP:-"$install_dir/Ergazis.app"}
if [ -z "${ERGASIS_APP:-}" ] && [ ! -d "$bundle" ] && [ -d "$install_dir/ergasis.app" ]; then
    bundle="$install_dir/ergasis.app"
fi
if [ ! -d "$bundle" ]; then
    printf 'Ergasis is not installed at %s\n' "$bundle" >&2
    exit 1
fi
for project in "$@"; do
    if [ ! -f "$project/ergasis.yaml" ]; then
        printf 'Missing ergasis.yaml in %s\n' "$project" >&2
        exit 1
    fi
done
if [ "$#" -gt 0 ]; then
    exec open -n -a "$bundle" --args "$@"
fi
exec open -a "$bundle"
