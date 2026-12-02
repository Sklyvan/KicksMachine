#!/usr/bin/env bash
# Runs policy.py with the best available Python 3.12+. Exit code is passed through (2 blocks).
dir="${CLAUDE_PROJECT_DIR:-$(cd "$(dirname "$0")/../.." && pwd)}"
for py in "$dir/tools/.venv/Scripts/python.exe" "$dir/tools/.venv/bin/python"; do
  if [ -x "$py" ]; then exec "$py" "$dir/.claude/hooks/policy.py" "$@"; fi
done
if command -v py >/dev/null 2>&1; then exec py -3.12 "$dir/.claude/hooks/policy.py" "$@"; fi
exec python3 "$dir/.claude/hooks/policy.py" "$@"
