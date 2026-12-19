#!/bin/bash
set -euo pipefail
archive=$1
listing=$(tar -tvf "$archive")
echo "$listing" | grep -E "setup\.sh|tools/nolimits-nlp_|app/open_nolimits2_|Contents/MacOS/"
for pattern in "setup\.sh$" "tools/nolimits-nlp_[a-z0-9_]+$" "app/open_nolimits2_linux_[a-z0-9]+$" "Contents/MacOS/Open NoLimits 2$"; do
    matches=$(echo "$listing" | grep -E "$pattern" || true)
    [ -z "$matches" ] && continue
    while IFS= read -r line; do
        case "${line:0:10}" in
            -rwxr-xr-x|-rwxrwxr-x) ;;
            *) echo "not executable: $line"; exit 1 ;;
        esac
    done <<< "$matches"
done
