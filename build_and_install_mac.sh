#!/bin/bash
# Builds the AO Bass Suite Audio Unit, installs it for Logic Pro, validates it with auval,
# and makes a double-clickable installer package in ./dist.
set -euo pipefail
cd "$(dirname "$0")"
ROOT="$(pwd)"

if ! xcode-select -p >/dev/null 2>&1; then
  echo "Apple's Command Line Tools are needed. Starting their installer; run this script again when it finishes."
  xcode-select --install || true
  exit 1
fi

if ! command -v cmake >/dev/null 2>&1; then
  if command -v brew >/dev/null 2>&1; then brew install cmake
  else python3 -m pip install --user --quiet cmake && export PATH="$(python3 -m site --user-base)/bin:$PATH"; fi
fi

cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target AOBassDrive_AU AOBassDrive_VST3 -j "$(sysctl -n hw.ncpu)"

COMPONENT="build/AOBassDrive_artefacts/Release/AU/AO Bass Suite.component"
VST3="build/AOBassDrive_artefacts/Release/VST3/AO Bass Suite.vst3"
codesign --force --deep --sign - "$COMPONENT"
codesign --force --deep --sign - "$VST3"

# Install for this user (no admin password needed)
DEST="$HOME/Library/Audio/Plug-Ins/Components"
mkdir -p "$DEST" "$HOME/Library/Audio/Plug-Ins/VST3"
rm -rf "$DEST/AO Bass Suite.component" "$HOME/Library/Audio/Plug-Ins/VST3/AO Bass Suite.vst3"
# Remove the old name too, so Logic does not see two copies of the same plug-in.
rm -rf "$DEST/AO Bass Drive.component" "$HOME/Library/Audio/Plug-Ins/VST3/AO Bass Drive.vst3"
cp -R "$COMPONENT" "$DEST/"
cp -R "$VST3" "$HOME/Library/Audio/Plug-Ins/VST3/"
xattr -dr com.apple.quarantine "$DEST/AO Bass Suite.component" 2>/dev/null || true
killall -9 AudioComponentRegistrar 2>/dev/null || true

echo "Validating with auval..."
auval -v aufx Aomc Prsn | tail -5

# One-click installer package for later / other Macs
STAGE="$(mktemp -d)"
mkdir -p "$STAGE/root" "$STAGE/scripts" dist
cp -R "$COMPONENT" "$STAGE/root/"
cp installer/postinstall "$STAGE/scripts/postinstall"
chmod +x "$STAGE/scripts/postinstall"
pkgbuild --root "$STAGE/root" --scripts "$STAGE/scripts" \
  --identifier com.personal.aobassdrive.pkg --version 1.0.0 \
  --install-location "/Library/Audio/Plug-Ins/Components" \
  "dist/AO Bass Suite Installer.pkg"
rm -rf "$STAGE"
echo
echo "Installed: $DEST/AO Bass Suite.component"
echo "Installer: $ROOT/dist/AO Bass Suite Installer.pkg"
