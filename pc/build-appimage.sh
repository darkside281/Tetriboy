#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "$0")" && pwd)"
cd "$ROOT"

make -j4

APPDIR="$ROOT/AppDir"
rm -rf "$APPDIR"
mkdir -p "$APPDIR/usr/bin" \
         "$APPDIR/usr/share/tetriboy/assets" \
         "$APPDIR/usr/share/icons/hicolor/scalable/apps" \
         "$APPDIR/usr/share/applications"

cp "$ROOT/tetriboy" "$APPDIR/usr/bin/tetriboy"
cp "$ROOT/assets/"*.ogg "$ROOT/assets/"*.svg "$APPDIR/usr/share/tetriboy/assets/"
rsvg-convert -w 256 -h 256 "$ROOT/assets/logo.svg" -o "$APPDIR/tetriboy.png"
cp "$ROOT/assets/logo.svg" "$APPDIR/usr/share/icons/hicolor/scalable/apps/tetriboy.svg"

cat > "$APPDIR/tetriboy.desktop" <<'EOF'
[Desktop Entry]
Type=Application
Name=Tetriboy Neo
Comment=Modern retro handheld falling-block puzzle game with LAN crossplay
Exec=tetriboy
Icon=tetriboy
Terminal=false
Categories=Game;ArcadeGame;
EOF
cp "$APPDIR/tetriboy.desktop" "$APPDIR/usr/share/applications/tetriboy.desktop"

cat > "$APPDIR/AppRun" <<'EOF'
#!/usr/bin/env bash
HERE="$(dirname "$(readlink -f "$0")")"
cd "$HERE/usr/share/tetriboy"
exec "$HERE/usr/bin/tetriboy" "$@"
EOF
chmod +x "$APPDIR/AppRun"

OUT="$ROOT/Tetriboy_Neo-x86_64.AppImage"
rm -f "$OUT" "$OUT.zsync"
UPD_INFO="gh-releases-zsync|darkside281|Tetriboy|latest|Tetriboy_Neo-*x86_64.AppImage.zsync"
ARCH=x86_64 appimagetool -u "$UPD_INFO" "$APPDIR" "$OUT"
rm -rf "$APPDIR"

echo "Built: $OUT"
ls -lh "$OUT" "$OUT.zsync"
