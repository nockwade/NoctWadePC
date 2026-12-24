#!/usr/bin/env bash
# Windows x64, Git Bash. Uses the same protoc plugins and release flags as upstream.
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build/tools
export GOBIN="$(cygpath -aw build/tools)"
export PATH="$PWD/build/tools:$PATH"
go install google.golang.org/protobuf/cmd/protoc-gen-go@v1.36.12
go install google.golang.org/grpc/cmd/protoc-gen-go-grpc@v1.6.2
GOOS=windows GOARCH=amd64 NO_UPDATER=1 DEST="$PWD/build/nwcore" bash script/build_go.sh
mv build/nwcore/{ThroneCore,NoctWadePCCore}.exe
