#!/bin/sh
# Windows release of SaniPaste: the exe, the portable zip, and the NSIS setup.
# Needs mingw-w64 (the same tools as scripts/build-windows-mingw.sh),
# makensis (NSIS 3), and python3.
# Usage: scripts/build-release.sh
# Writes, into dist/:
#   SaniPaste.exe
#   SaniPaste-v<version>-win64.zip
#   SaniPaste-v<version>-setup.exe
#   SaniPaste-v<version>-SHA256SUMS.txt
# The setup is unsigned. Nothing is published.

set -eu
cd "$(dirname "$0")/.."
ROOT="$(pwd)"

VERSION=$(sed -n 's/^#define SANIPASTE_VERSION_STR "\(.*\)"/\1/p' src/version.h | head -1)
if [ -z "$VERSION" ]; then
  echo "Could not read SANIPASTE_VERSION_STR from src/version.h" >&2
  exit 1
fi
# 1.0.0 -> 1.0.0.0. Windows version resources want four numbers.
VERSION4=$(printf '%s' "$VERSION" | awk -F. '{
  if (NF < 3) exit 1
  patch=$3; split(patch, a, "-"); printf "%s.%s.%s.0\n", $1, $2, a[1]
}')
if [ -z "$VERSION4" ]; then
  echo "Could not turn $VERSION into a four-part version" >&2
  exit 1
fi

APP_NAME="SaniPaste"
APP_EXE="SaniPaste.exe"
PUBLISHER="PrimeCrew Software"

./scripts/build-windows-mingw.sh
EXE="$ROOT/dist/$APP_EXE"
[ -f "$EXE" ] || { echo "missing $EXE" >&2; exit 1; }

ZIP="$ROOT/dist/${APP_NAME}-v${VERSION}-win64.zip"
SETUP="$ROOT/dist/${APP_NAME}-v${VERSION}-setup.exe"
SUMS="$ROOT/dist/${APP_NAME}-v${VERSION}-SHA256SUMS.txt"
rm -f "$ZIP" "$SETUP" "$SUMS"

# Offline user guide: docs/*.md -> HTML + images. Help opens docs\index.html next to the exe.
DOCS_HTML="$ROOT/dist/guide-html"
rm -rf "$DOCS_HTML"
python3 "$ROOT/scripts/docs_to_html.py" "$ROOT/docs" "$DOCS_HTML"
# Keep a generated copy in docs/ so a source checkout can open the guide too.
python3 - "$DOCS_HTML" "$ROOT/docs" <<'PY'
import os, shutil, sys
src, dst = sys.argv[1:3]
for name in sorted(os.listdir(src)):
    if name.endswith(".html"):
        shutil.copyfile(os.path.join(src, name), os.path.join(dst, name))
PY

python3 - "$ZIP" "$EXE" "$ROOT/README.md" "$ROOT/LICENSE" "$ROOT/COPYRIGHT" "$DOCS_HTML" <<'PY'
import os, sys, zipfile
zpath, exe, readme, license_path, copyright_path, docs = sys.argv[1:7]
with zipfile.ZipFile(zpath, "w", zipfile.ZIP_DEFLATED) as z:
    z.write(exe, "SaniPaste.exe")
    z.write(readme, "README.md")
    z.write(license_path, "LICENSE")
    z.write(copyright_path, "COPYRIGHT")
    for root, _, files in sorted(os.walk(docs)):
        for name in sorted(files):
            path = os.path.join(root, name)
            arc = "docs/" + os.path.relpath(path, docs).replace(os.sep, "/")
            z.write(path, arc)
    # README.md on the landing page and in the zip shows guide screenshots that the
    # offline guide itself does not embed.
    for extra in ("guide-light.png", "guide-dark.png", "tray-menu-dark.png"):
        src = os.path.join("docs", "images", extra)
        arc = "docs/images/" + extra
        if os.path.isfile(src) and arc not in z.namelist():
            z.write(src, arc)
    names = z.namelist()
# The program and the guide sit at the zip root, not inside a version folder.
need = ["SaniPaste.exe", "README.md", "LICENSE", "COPYRIGHT", "docs/index.html"]
missing = [n for n in need if n not in names]
if missing:
    sys.exit("portable zip is missing: " + ", ".join(missing))
allowed = {"SaniPaste.exe", "README.md", "LICENSE", "COPYRIGHT"}
if any("/" not in n and n not in allowed for n in names):
    sys.exit("unexpected file at the zip root: " + ", ".join(names))
print("zip entries:")
for n in names:
    print(" ", n)
PY

command -v makensis >/dev/null || { echo "makensis not found (apt install nsis)" >&2; exit 1; }
makensis -V2 -INPUTCHARSET UTF8 \
  -DAPP_NAME="$APP_NAME" \
  -DAPP_ID="SaniPaste" \
  -DAPP_DIRNAME="SaniPaste" \
  -DAPP_EXE="$APP_EXE" \
  -DAPP_VERSION="$VERSION" \
  -DVERSION4="$VERSION4" \
  -DPUBLISHER="$PUBLISHER" \
  -DICON="$ROOT/src/sanipaste.ico" \
  -DEXE_PATH="$EXE" \
  -DSRC_DIR="$ROOT" \
  -DDOCS_DIR="$DOCS_HTML" \
  -DOUTFILE="$SETUP" \
  installer/installer.nsi

(
  cd "$ROOT/dist"
  sha256sum \
    "${APP_NAME}-v${VERSION}-win64.zip" \
    "${APP_NAME}-v${VERSION}-setup.exe" \
    "$APP_EXE" \
    > "${APP_NAME}-v${VERSION}-SHA256SUMS.txt"
)
echo "---- $SUMS"
cat "$SUMS"
