#!/usr/bin/env bash
set -euo pipefail

checker=bash
if [[ ${RUNNER_OS:-} == macOS ]]; then
  checker=/bin/bash
fi

case "${1:-checkout}" in
  checkout)
    scripts=(.github/scripts/*.sh .github/scripts/release-config.site
      autogen.sh src/univalue/autogen.sh share/genbuild.sh)
    ;;
  generated)
    scripts=(configure src/univalue/configure build-aux/config.guess build-aux/config.sub)
    ;;
  *)
    printf 'Usage: %s [checkout|generated]\n' "$0" >&2
    exit 2
    ;;
esac

for script in "${scripts[@]}"; do
  printf 'Checking shell syntax: %s\n' "$script"
  "$checker" -n "$script"
done
