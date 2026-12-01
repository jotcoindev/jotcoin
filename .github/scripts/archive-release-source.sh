#!/usr/bin/env bash
# Keep the matching rebuild inputs beside the binary release artifacts.
set -euo pipefail
platform=$1
variant=$2
work="build/sources-$platform-$variant"
mkdir -p release-source
git archive --format=tar.gz --prefix=jotcoin/ --output="$work/jotcoin-source.tar.gz" HEAD
tar -cf "release-source/jotcoin-source-$platform-$variant.tar" \
  -C "$work" jotcoin-source.tar.gz downloads
