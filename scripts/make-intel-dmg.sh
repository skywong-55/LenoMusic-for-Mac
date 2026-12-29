#!/bin/sh
set -e
# 重编 Intel 原生库（ARM 打包会覆盖）
clang -dynamiclib -O2 -o ~/LenoBuild/LenoLang/build/leno_module/LenoSDL3/lib/mac/sdl3_native.dylib ~/LenoBuild/mac-src/sdl3_native.c
codesign --force --sign - ~/LenoBuild/LenoLang/build/leno_module/LenoSDL3/lib/mac/sdl3_native.dylib
find ~/LenoBuild -name "*.lenb" -delete
cd ~/LenoBuild/LenoMusic
../LenoLang/build/leno -p --onefile musicdl_gui.leno
APP="$HOME/Desktop/LenoMusic.app"
SRC="$HOME/LenoBuild/LenoMusic/dist/musicdl_gui"
ICNS="$HOME/Downloads/MusicDownloader.icns"
rm -rf "$APP"
mkdir -p "$APP/Contents/MacOS" "$APP/Contents/Resources"
cp "$SRC" "$APP/Contents/MacOS/LenoMusic"
chmod +x "$APP/Contents/MacOS/LenoMusic"
cp "$ICNS" "$APP/Contents/Resources/app.icns"
cat > "$APP/Contents/Info.plist" <<'PLIST'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
  <key>CFBundleName</key><string>LenoMusic</string>
  <key>CFBundleDisplayName</key><string>LenoMusic</string>
  <key>CFBundleExecutable</key><string>LenoMusic</string>
  <key>CFBundleIdentifier</key><string>local.leno.music</string>
  <key>CFBundleVersion</key><string>1.0</string>
  <key>CFBundleShortVersionString</key><string>1.0</string>
  <key>CFBundlePackageType</key><string>APPL</string>
  <key>CFBundleIconFile</key><string>app</string>
  <key>NSHighResolutionCapable</key><true/>
  <key>LSMinimumSystemVersion</key><string>11.0</string>
</dict>
</plist>
PLIST
codesign --force --sign - "$APP/Contents/MacOS/LenoMusic" || true
codesign --force --sign - "$APP" || true
echo SIGN-DONE
STAGE=$(mktemp -d)
cp -R "$APP" "$STAGE/"
ln -s /Applications "$STAGE/Applications"
rm -f "$HOME/Desktop/LenoMusic-Intel.dmg"
hdiutil create -volname "LenoMusic" -srcfolder "$STAGE" -ov -format UDZO "$HOME/Desktop/LenoMusic-Intel.dmg" >/dev/null
rm -rf "$STAGE"
ls -lh "$HOME/Desktop/LenoMusic-Intel.dmg"
echo DMG-OK
