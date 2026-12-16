#!/usr/bin/env bash
# Run from the release checkout after downloading the three build artifacts.
set -euo pipefail

tag=${GITHUB_REF_NAME:?}
[[ "$tag" =~ ^v[0-9]+\.[0-9]+\.[0-9]+$ ]] || { echo "Invalid release tag: $tag" >&2; exit 1; }
ref="refs/tags/$tag"
commit=$(git rev-parse --verify "$ref^{commit}")
[[ "$commit" == "$GITHUB_SHA" && "$commit" == "$(git rev-parse HEAD)" ]] ||
    { echo "Tag does not match the build" >&2; exit 1; }
git merge-base --is-ancestor "$commit" refs/remotes/origin/master ||
    { echo "Release commit is not on master" >&2; exit 1; }

files=(ergasis-macos-arm64.tar.gz ergasis-windows-x64.tar.gz "ergasis_${tag#v}_amd64.deb")
sources=(ergasis-macos-arm64 ergasis-windows-x64 ergasis-linux-x64)
out=$(mktemp -d)
for i in "${!files[@]}"; do
    path="artifacts/${sources[i]}/${files[i]}"
    [[ -f "$path" && -s "$path" && ! -L "$path" ]] ||
        { echo "Missing or empty package: $path" >&2; exit 1; }
    cp "$path" "$out/"
done
(cd "$out" && sha256sum "${files[@]}" > SHA256SUMS)

# Compare tag objects, not just commits: an annotation can change independently.
local_tag=$(git rev-parse --verify "$ref")
remote_tag=$(gh api "repos/$GITHUB_REPOSITORY/git/ref/tags/$tag" --jq .object.sha)
[[ "$local_tag" == "$remote_tag" ]] || { echo "Remote tag changed" >&2; exit 1; }

# --notes-from-tag requires a local checkout and is incompatible with --repo.
gh release create "$tag" --verify-tag --title "Ergasis $tag" --notes-from-tag \
    "${files[@]/#/$out/}" "$out/SHA256SUMS"
