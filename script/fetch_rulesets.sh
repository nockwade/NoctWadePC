#!/usr/bin/env bash
# Stage only the checked-in snapshots referenced by our local presets.
set -euo pipefail
dest=${1:?usage: fetch_rulesets.sh <dir>}
res=$(cd "$(dirname "$0")/../res" && pwd)
mkdir -p "$dest"
while read -r hash file; do
    [[ $hash =~ ^[0-9a-f]{64}$ && $file =~ ^[a-z0-9-]+\.srs$ ]] || exit 1
    install -m 644 "$res/rule-sets/$file" "$dest/$file"
done < "$res/rule-sets.sha256"
(cd "$dest" && sha256sum --strict -c "$res/rule-sets.sha256")
