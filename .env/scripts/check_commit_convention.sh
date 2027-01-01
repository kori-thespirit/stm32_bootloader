#!/usr/bin/env bash
pattern='^([A-Z]+-[0-9]+ )?(build|feat|fix|docs|refactor|test|chore)(\([a-z0-9-]+\))?!?: .+'
if ! head -n1 "$1" | grep -qE "$pattern"; then
  echo "ERROR: Expected commit convention rule"
  echo "e.g. feat(api): add feature 1"
  exit 1
fi
