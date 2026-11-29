#!/bin/bash
# Oscar Video Analyzer: double-click to start. The first start installs what
# it needs (a few minutes, about 1 GB); later starts open in a few seconds.
cd "$(dirname "$0")" || exit 1
if [ ! -x .venv/bin/python ] || ! .venv/bin/python -c "import ultralytics, mlx_whisper" 2>/dev/null; then
  PY=""
  for p in python3.13 python3.12 python3.11 python3; do
    if command -v "$p" >/dev/null 2>&1; then PY="$p"; break; fi
  done
  if [ -z "$PY" ]; then
    echo "Python 3 is not installed. Install it from https://www.python.org and start again."
    read -r -p "Press Enter to close." _; exit 1
  fi
  echo "First start: installing Oscar Video Analyzer (a few minutes)…"
  "$PY" -m venv .venv && .venv/bin/pip install -q --upgrade pip && .venv/bin/pip install -q ultralytics mlx-whisper || {
    echo "Installation failed."; read -r -p "Press Enter to close." _; exit 1; }
fi
exec .venv/bin/python app.py "$@"
