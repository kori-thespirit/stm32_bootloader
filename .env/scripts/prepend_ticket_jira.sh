#!/usr/bin/env bash
ticket=$(git branch --show-current | grep -oE '[A-Z]+-[0-9]+')
if [ -n "$ticket" ] && ! head -n1 "$1" | grep -qw "$ticket"; then
    sed -i.bak "1s/^/$ticket /" "$1" && rm "$1.bak"
fi
