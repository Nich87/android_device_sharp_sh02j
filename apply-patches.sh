#!/usr/bin/env bash
# SPDX-License-Identifier: Apache-2.0
set -euo pipefail

device=$(cd "$(dirname "$0")" && pwd -P)
cd "$device/../../.."
mode=apply
optional=false
for arg in "$@"; do
    case "$arg" in
        --check|--revert)
            [[ $mode == apply ]] || { echo "Choose one operation" >&2; exit 2; }
            mode=${arg#--} ;;
        --optional) optional=true ;;
        *) echo "Usage: $0 [--check|--revert] [--optional]" >&2; exit 2 ;;
    esac
done

# Preflight the entire series before modifying any project. Do not touch indexes.
pending=()
while read -r repo patch; do
    [[ $patch != optional/* || $optional == true ]] || continue
    file=$device/patches/$patch
    [[ $(git -C "$repo" rev-parse --show-toplevel) == "$PWD/$repo" ]] || {
        echo "Missing project: $repo" >&2
        exit 1
    }
    if git -C "$repo" apply --reverse --check "$file" 2>/dev/null; then
        echo "$repo: applied"
        [[ $mode == revert ]] || continue
    elif git -C "$repo" apply --check "$file"; then
        echo "$repo: applicable"
        [[ $mode == apply ]] || continue
    else
        echo "$repo: patch conflict, inspect local changes and patches/revisions.json" >&2
        exit 1
    fi
    pending+=("$repo" "$file")
done < "$device/patches/series"

flags=()
if [[ $mode == revert ]]; then flags+=(--reverse); fi
for ((i=0; i<${#pending[@]}; i+=2)); do
    git -C "${pending[i]}" apply "${flags[@]}" "${pending[i+1]}"
done
