#!/bin/bash
# Oscar Video Analyzer: double-click to start. The first start installs what
# it needs, even on a Mac with nothing installed: Homebrew (it asks first),
# Python 3.13, ffmpeg and the Python packages. That takes a few minutes and
# about 2 GB. Later starts open in a few seconds.
cd "$(dirname "$0")" || exit 1
export PATH="/opt/homebrew/bin:/usr/local/bin:$PATH"

fail() {
  echo
  echo "$1"
  read -r -p "Press Enter to close." _
  exit 1
}

# A Python the analyzer works with: 3.11, 3.12 or 3.13.
find_python() {
  for p in python3.13 python3.12 python3.11 python3; do
    if command -v "$p" >/dev/null 2>&1 &&
       "$p" -c 'import sys; sys.exit(not (3, 11) <= sys.version_info[:2] <= (3, 13))' 2>/dev/null; then
      command -v "$p"
      return 0
    fi
  done
  return 1
}

need_brew() {
  command -v brew >/dev/null 2>&1 && return 0
  echo "Homebrew is needed to install $1. It is the usual installer for Mac tools (https://brew.sh)."
  read -r -p "Install Homebrew now? It asks for your Mac password. [y/N] " answer
  [[ "$answer" =~ ^[YySs] ]] || fail "Install Homebrew from https://brew.sh, then start again."
  /bin/bash -c "$(curl -fsSL https://raw.githubusercontent.com/Homebrew/install/HEAD/install.sh)" ||
    fail "Homebrew did not install."
  eval "$(/opt/homebrew/bin/brew shellenv 2>/dev/null || /usr/local/bin/brew shellenv)"
}

ready() {
  [ -x .venv/bin/python ] && command -v ffmpeg >/dev/null 2>&1 &&
    .venv/bin/python -c "import ultralytics, mlx_whisper" 2>/dev/null
}

if ! ready; then
  [ "$(uname -m)" = "arm64" ] || fail "Oscar Video Analyzer needs a Mac with Apple Silicon (M1 or later)."
  echo "First start: installing Oscar Video Analyzer (a few minutes)…"

  if ! command -v ffmpeg >/dev/null 2>&1; then
    need_brew "ffmpeg"
    echo "Installing ffmpeg…"
    brew install ffmpeg || fail "ffmpeg did not install."
  fi

  PY="$(find_python)"
  if [ -z "$PY" ]; then
    need_brew "Python 3.13"
    echo "Installing Python 3.13…"
    brew install python@3.13 || fail "Python 3.13 did not install."
    PY="$(find_python)" || fail "Python 3.13 is installed but not found. Open a new terminal and start again."
  fi

  # A .venv made with another Python is rebuilt.
  if [ -x .venv/bin/python ] &&
     ! .venv/bin/python -c 'import sys; sys.exit(not (3, 11) <= sys.version_info[:2] <= (3, 13))' 2>/dev/null; then
    rm -rf .venv
  fi
  echo "Installing the Python packages (about 1 GB)…"
  { [ -x .venv/bin/python ] || "$PY" -m venv .venv; } &&
    .venv/bin/pip install -q --upgrade pip &&
    .venv/bin/pip install -q -r requirements.txt ||
    fail "The Python packages did not install. Check the internet connection and start again."
  echo "Done. The first analysis also downloads the voice model (about 1.6 GB)."
fi
exec .venv/bin/python app.py "$@"
