#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
python3.12 -c 'import platform,struct,sys; sys.exit(0 if sys.version_info[:2]==(3,12) and struct.calcsize("P")==8 and platform.machine()=="arm64" else 1)' || {
  echo 'This setup requires Python 3.12 on an Apple Silicon Mac.'
  exit 1
}
python3.12 -m venv .venv
.venv/bin/python -m pip install -r requirements.txt
.venv/bin/python check_env.py
echo 'Setup complete. Edit train_model.py, then run:'
echo '.venv/bin/python train_model.py'
