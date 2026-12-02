#!/bin/zsh
set -eu
TASK_REPO_ROOT="${0:A:h}"
cd "$TASK_REPO_ROOT"
python3 "$TASK_REPO_ROOT/tools/reset_nano_passcode.py"
