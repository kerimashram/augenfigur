#!/bin/bash
# Veröffentlicht die Anleitung auf GitHub Pages.
#
# Voraussetzung:  gh auth login   (einmalig, Geräte-Code im Browser bestätigen)
# Aufruf:         tools/deploy-github.sh [repo-name]
#
# Ablauf: Seite mit der richtigen URL bauen -> docs/ füllen -> Repo anlegen
#         (falls nötig) -> pushen -> GitHub Pages auf docs/ stellen.
set -euo pipefail
cd "$(dirname "$0")/.."
# Ein ungültiger GITHUB_TOKEN in der Umgebung würde den gh-Login überdecken
unset GITHUB_TOKEN GH_TOKEN || true
ROOT=$(pwd)
REPO=${1:-augenfigur}

if ! gh auth status >/dev/null 2>&1; then
  echo "gh ist nicht angemeldet. Bitte einmal ausführen:  gh auth login"
  echo "  (GitHub.com -> HTTPS -> Login mit Browser -> Geräte-Code bestätigen)"
  echo "Danach dieses Skript erneut starten."
  exit 1
fi

OWNER=$(gh api user --jq .login)
URL="https://${OWNER}.github.io/${REPO}/"
echo "Ziel: $URL"

echo "== 1. Seite bauen (QR-Code für $URL)"
python3 tools/build-page.py "$URL"

echo "== 2. docs/ füllen"
rm -rf docs
mkdir -p docs/firmware docs/arduino docs/figur
cp web/index.html web/karte.html web/flash.html web/manifest.json docs/
cp web/firmware/augenfigur_071.bin docs/firmware/
cp firmware/augenfigur/augenfigur.ino firmware/augenfigur/augen.h firmware/augenfigur/displays.h docs/arduino/
cp preview/augen_160.png docs/arduino/vorschau_160.png
cp figur/bezel_body.stl figur/bezel_lid.stl docs/figur/
cat > docs/.nojekyll <<'EOF'
EOF

echo "== 3. Repo anlegen (falls nötig) und pushen"
if ! gh repo view "${OWNER}/${REPO}" >/dev/null 2>&1; then
  gh repo create "${REPO}" --public --description "Augen-Figur: 3D-Figur mit TFT-Augen (ESP32-C3 + GC9D01 0,71 Zoll)"
fi
git init -q 2>/dev/null || true
git add -A
git commit -qm "Augen-Figur: Anleitung, Firmware, QR-Karte" || true
git branch -M main
git remote remove origin 2>/dev/null || true
git remote add origin "git@github.com:${OWNER}/${REPO}.git"
git push -u origin main

echo "== 4. GitHub Pages einschalten"
gh api -X POST "repos/${OWNER}/${REPO}/pages" \
  -f "source[branch]=main" -f "source[path]=/docs" >/dev/null 2>&1 \
  || gh api -X PUT "repos/${OWNER}/${REPO}/pages" \
       -f "source[branch]=main" -f "source[path]=/docs" >/dev/null 2>&1 \
  || echo "  (Pages evtl. schon aktiv – bitte in Settings → Pages prüfen: main /docs)"

echo
echo "Fertig. Nach 1–2 Minuten erreichbar:"
echo "  $URL"
echo "  ${URL}flash.html   (Flashen im Browser)"
echo "QR-Code steckt in docs/index.html und docs/karte.html – Karte drucken: docs/karte.html"
