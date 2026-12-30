#!/bin/bash
set -e

rm -rf $DEST
mkdir -p $DEST

#### copy exe ####
cp $GITHUB_WORKSPACE/build/NoctWadePC.exe $DEST
cp $GITHUB_WORKSPACE/build/NoctWadePC.pdb $DEST || true

source "$(dirname "$0")/extract_core_artifact.sh"

bash "$(dirname "$0")/fetch_rulesets.sh" "$DEST/rule-sets"
