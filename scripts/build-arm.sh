#!/bin/sh
# ARM64 交叉打包：在 Intel Mac 上编 arm64 运行时+原生库，打包 ARM 版 .app 到桌面
# 原理：字节码与架构无关；打包器用 Intel leno 跑，嵌入的 leno_vm 与 dylib 换 arm64
set -e
cd ~/LenoBuild
ARM=~/LenoBuild/arm-build
mkdir -p "$ARM/mac"
CC="clang -arch arm64"

echo "== 1. arm64 leno_vm =="
cd ~/LenoBuild/LenoLang
SRC=""
for f in $(tr -d '\r' < sources_core.txt | grep -v '^[[:space:]]*$' | tr '\\' '/') \
         $(tr -d '\r' < sources_vm.txt | grep -v '^[[:space:]]*$' | tr '\\' '/'); do
  SRC="$SRC $f"
done
$CC -o "$ARM/leno_vm" $SRC src/module/ffi/leno_ffi_arm64.c -Isrc -std=c99 -O2 -s -DLENO_VM_ONLY -lm -lpthread -liconv
file "$ARM/leno_vm"

echo "== 2. arm64 原生库 =="
cd ~/LenoBuild
$CC -dynamiclib -O2 -o "$ARM/mac/crypto_native.dylib" mac-src/crypto_native.c
$CC -dynamiclib -O2 -o "$ARM/mac/zlib_native.dylib" mac-src/zlib_native.c -lz
$CC -dynamiclib -O2 -o "$ARM/mac/image_native.dylib" mac-src/image_native.c
$CC -dynamiclib -O2 -o "$ARM/mac/sdl3_native.dylib" mac-src/sdl3_native.c
$CC -dynamiclib -O2 -o "$ARM/mac/miniaudio.dylib" mac-src/miniaudio_wrapper.c \
  -framework CoreAudio -framework AudioToolbox -framework CoreFoundation
for f in "$ARM"/mac/*.dylib; do file "$f"; done

echo "== 3. SDL3 / SDL3_ttf arm64 切片 =="
for name in SDL3 SDL3_ttf; do
  if [ "$name" = SDL3 ]; then URL="https://github.com/libsdl-org/SDL/releases/download/release-3.4.22/SDL3-3.4.22.dmg";
  else URL="https://github.com/libsdl-org/SDL_ttf/releases/download/release-3.2.2/SDL3_ttf-3.2.2.dmg"; fi
  [ -f "/tmp/$name.dmg" ] || curl -L -o "/tmp/$name.dmg" "$URL"
  MNT=$(mktemp -d)
  hdiutil attach -nobrowse -mountpoint "$MNT" "/tmp/$name.dmg" >/dev/null
  BIN=$(find "$MNT" -path "*macos-arm64_x86_64/$name.framework/Versions/A/$name" | head -1)
  lipo "$BIN" -thin arm64 -output "$ARM/mac/$name.dylib"
  hdiutil detach "$MNT" >/dev/null
  install_name_tool -id "@rpath/$name.dylib" "$ARM/mac/$name.dylib"
  codesign --force --sign - "$ARM/mac/$name.dylib"
  file "$ARM/mac/$name.dylib"
done
install_name_tool -change "@rpath/SDL3.framework/Versions/A/SDL3" "@loader_path/SDL3.dylib" "$ARM/mac/SDL3_ttf.dylib" 2>/dev/null || true
otool -L "$ARM/mac/SDL3_ttf.dylib" | head -5

echo "== 4. 换装 arm64 库并打包 =="
MOD=~/LenoBuild/LenoLang/build/leno_module
# 备份 Intel 版
mkdir -p "$ARM/intel-backup"
cp ~/LenoBuild/LenoLang/build/leno_vm "$ARM/intel-backup/leno_vm"
for m in LenoCrypto LenoZlib LenoImage LenoSDL3 LenoMusic; do
  cp -R "$MOD/$m/lib/mac" "$ARM/intel-backup/$m-mac"
done
restore() {
  cp "$ARM/intel-backup/leno_vm" ~/LenoBuild/LenoLang/build/leno_vm
  for m in LenoCrypto LenoZlib LenoImage LenoSDL3 LenoMusic; do
    rm -rf "$MOD/$m/lib/mac"; cp -R "$ARM/intel-backup/$m-mac" "$MOD/$m/lib/mac"
  done
  echo "Intel 版已恢复"
}
trap restore EXIT
cp "$ARM/leno_vm" ~/LenoBuild/LenoLang/build/leno_vm
cp "$ARM/mac/crypto_native.dylib" "$MOD/LenoCrypto/lib/mac/"
cp "$ARM/mac/zlib_native.dylib" "$MOD/LenoZlib/lib/mac/"
cp "$ARM/mac/image_native.dylib" "$MOD/LenoImage/lib/mac/"
cp "$ARM/mac/SDL3.dylib" "$ARM/mac/SDL3_ttf.dylib" "$ARM/mac/sdl3_native.dylib" "$MOD/LenoSDL3/lib/mac/"
cp "$ARM/mac/miniaudio.dylib" "$MOD/LenoMusic/lib/mac/"
cd ~/LenoBuild/LenoMusic
../LenoLang/build/leno -c musicdl_gui.leno
ls -lh musicdl_gui.lenb

echo "== 5. 做 ARM .app 到桌面（分体式，避开尾部数据签名问题）=="
APP="$HOME/Desktop/LenoMusic-ARM.app"
rm -rf "$APP"
mkdir -p "$APP/Contents/MacOS" "$APP/Contents/Resources"
cp "$ARM/leno_vm" "$APP/Contents/MacOS/leno_vm"
cp musicdl_gui.lenb "$APP/Contents/Resources/app.lenb"
cp "$ARM"/mac/*.dylib "$APP/Contents/MacOS/"
cp -R images "$APP/Contents/Resources/images"
cat > "$APP/Contents/MacOS/LenoMusic" <<'LAUNCH'
#!/bin/sh
DIR="$(cd "$(dirname "$0")" && pwd)"
cd "$DIR"
exec "$DIR/leno_vm" "$DIR/../Resources/app.lenb" "$@"
LAUNCH
chmod +x "$APP/Contents/MacOS/LenoMusic" "$APP/Contents/MacOS/leno_vm"
cp ~/Downloads/MusicDownloader.icns "$APP/Contents/Resources/app.icns"
cat > "$APP/Contents/Info.plist" <<'PLIST'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
  <key>CFBundleName</key><string>LenoMusic</string>
  <key>CFBundleDisplayName</key><string>LenoMusic</string>
  <key>CFBundleExecutable</key><string>LenoMusic</string>
  <key>CFBundleIdentifier</key><string>local.laowang.musicdl.arm</string>
  <key>CFBundleVersion</key><string>1.0</string>
  <key>CFBundleShortVersionString</key><string>1.0</string>
  <key>CFBundlePackageType</key><string>APPL</string>
  <key>CFBundleIconFile</key><string>app</string>
  <key>NSHighResolutionCapable</key><true/>
  <key>LSMinimumSystemVersion</key><string>11.0</string>
</dict>
</plist>
PLIST
codesign --force --sign - "$APP/Contents/MacOS/leno_vm"
for f in "$APP"/Contents/MacOS/*.dylib; do codesign --force --sign - "$f"; done
codesign --force --sign - "$APP"
codesign --verify --deep --strict "$APP" && echo "SIGN OK"
echo "ARM APP DONE: $APP"
