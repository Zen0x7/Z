#!/usr/bin/env bash
# Builds the documentation site and drives the playground in headless Chrome.
#
# The site smoke test needs node, yarn and a Chrome binary. It exits 0 with a message when any of
# them is missing, so the local all-checks runner can call it unconditionally.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
SITE="$ROOT/site"

if ! command -v node > /dev/null 2>&1 || ! command -v yarn > /dev/null 2>&1; then
  echo "site: skipped (node or yarn is not installed)"
  exit 0
fi

if [[ ! -d "$SITE/node_modules" ]]; then
  echo "site: skipped (run 'cd site && yarn install' first)"
  exit 0
fi

echo "site: building"
(cd "$SITE" && yarn build > /dev/null)

echo "site: running the playground smoke test"
node "$ROOT/scripts/check_site.mjs" "$@"
