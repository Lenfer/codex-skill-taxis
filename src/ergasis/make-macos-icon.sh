#!/bin/sh
set -eu

source_image=$1
output_icon=$2
work_dir=$(mktemp -d)
trap 'rm -rf "$work_dir"' EXIT

iconset="$work_dir/Ergasis.iconset"
mkdir "$iconset"
for size in 16 32 128 256 512; do
    doubled=$((size * 2))
    sips -z "$size" "$size" "$source_image" --out "$iconset/icon_${size}x${size}.png" >/dev/null
    sips -z "$doubled" "$doubled" "$source_image" --out "$iconset/icon_${size}x${size}@2x.png" >/dev/null
done

iconutil -c icns "$iconset" -o "$work_dir/ergasis.icns"
mv "$work_dir/ergasis.icns" "$output_icon"
