#!/usr/bin/env bash
# Windows x64, Git Bash. Reuse matching local generators when offline.
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build/tools
export GOBIN="$(cygpath -aw build/tools)"
export PATH="$PWD/build/tools:$PATH"
if [[ $(protoc-gen-go --version 2>/dev/null) != *' v1.36.12' ]]; then
    go install google.golang.org/protobuf/cmd/protoc-gen-go@v1.36.12
fi
if [[ $(protoc-gen-go-grpc --version 2>/dev/null) != 'protoc-gen-go-grpc 1.6.2' ]]; then
    go install google.golang.org/grpc/cmd/protoc-gen-go-grpc@v1.6.2
fi
GOOS=windows GOARCH=amd64 DEST="$PWD/build/nwcore" bash script/build_go.sh
