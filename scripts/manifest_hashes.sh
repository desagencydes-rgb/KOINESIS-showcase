#!/bin/sh
# Writes SHA-256 hashes of every tracked deliverable. Usage:
#   sh scripts/manifest_hashes.sh > results/MANIFEST_SHA256.txt
set -eu
# macOS ships shasum; Git Bash on Windows and most Linux systems ship sha256sum.
# Git Bash's sha256sum marks files as binary ("<hash> *<file>"); the sed below
# keeps the macOS "<hash>  <file>" format on every platform.
if command -v shasum >/dev/null 2>&1; then SHA="shasum -a 256"; else SHA="sha256sum"; fi
echo "# KOINESIS deliverable hashes"
echo "# branch $(git rev-parse --abbrev-ref HEAD) commit $(git rev-parse HEAD)"
echo "# generated $(date -u +%Y-%m-%dT%H:%MZ)"
git ls-files | grep -v '^results/MANIFEST_SHA256.txt$' | while read -r f; do
  $SHA "$f" | sed 's/ \*/  /'
done
