#!/bin/sh
set -eu

bundle=${ERGASIS_APP:-"$HOME/.codex/skills/project-structure/.bin/ergasis.app"}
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
