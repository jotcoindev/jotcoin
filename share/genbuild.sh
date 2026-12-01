#!/bin/sh
# Copyright (c) 2012-2016 The Bitcoin Core developers
# Distributed under the MIT software license, see the accompanying
# file COPYING or http://www.opensource.org/licenses/mit-license.php.

if [ $# -gt 1 ]; then
    cd "$2" || exit 1
fi
if [ $# -gt 0 ]; then
    FILE="$1"
    shift
    if [ -f "$FILE" ]; then
        INFO="$(head -n 1 "$FILE")"
    fi
else
    echo "Usage: $0 <filename> <srcroot> <version>"
    exit 1
fi

DESC=""
SUFFIX=""
if command -v git >/dev/null 2>&1 && [ "$(git rev-parse --is-inside-work-tree 2>/dev/null)" = "true" ]; then
    SUFFIX=$(git rev-parse --short HEAD)
    if ! WORKTREE=$(GIT_OPTIONAL_LOCKS=0 git status --porcelain --untracked-files=normal --ignore-submodules=none); then
        SUFFIX="$SUFFIX-unknown-status"
    elif [ -n "$WORKTREE" ]; then
        SUFFIX="$SUFFIX-dirty"
    elif [ -n "$2" ] && [ "$(git rev-parse "refs/tags/v$2^{commit}" 2>/dev/null)" = "$(git rev-parse HEAD)" ]; then
        DESC="v$2"
    fi
fi

if [ -n "$DESC" ]; then
    NEWINFO="#define BUILD_DESC \"$DESC\""
elif [ -n "$SUFFIX" ]; then
    NEWINFO="#define BUILD_SUFFIX $SUFFIX"
else
    NEWINFO="// No build information available"
fi

# only update build.h if necessary
if [ "$INFO" != "$NEWINFO" ]; then
    echo "$NEWINFO" >"$FILE"
fi
