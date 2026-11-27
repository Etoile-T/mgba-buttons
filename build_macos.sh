#!/bin/sh
# 「mGBA（ボタン付き）」を このリポジトリから 作る（macOS）。
#   元は mGBA 0.10.5（https://github.com/mgba-emu/mgba の タグ 0.10.5、MPL-2.0）に、ボタンの 列などを 足した もの。
#   要る もの: Homebrew の qt@5（keg-only。ここでだけ CMAKE_PREFIX_PATH で 指す。PATH や link は 変えない）と libpng。
#   できる もの: build-buttons/dist/mGBA（ボタン付き）.app
#     （Qt5 の 部品と libpng を 中に 入れ、ad-hoc 署名。バンドル ID は com.pret.porymap-ja.mgba-buttons）
set -eu
cd "$(dirname "$0")"
QT5="$(brew --prefix qt@5)"
PNG="$(brew --prefix libpng)"
[ -x "$QT5/bin/macdeployqt" ] || { echo "qt@5 が ありません（brew install qt@5）" >&2; exit 1; }
WORK=build-buttons
APP_NAME="mGBA（ボタン付き）"
BUNDLE_ID="com.pret.porymap-ja.mgba-buttons"


cmake -S . -B "$WORK/build" -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DCMAKE_BUILD_TYPE=Release -DSKIP_GIT=ON \
    -DCMAKE_PREFIX_PATH="$QT5;$PNG" -DCMAKE_OSX_DEPLOYMENT_TARGET=14.4 \
    -DBUILD_QT=ON -DBUILD_SDL=OFF -DBUILD_LIBRETRO=OFF -DBUILD_PERF=OFF -DBUILD_TEST=OFF -DBUILD_SUITE=OFF \
    -DBUILD_CINEMA=OFF -DBUILD_EXAMPLE=OFF -DBUILD_SHARED=OFF -DBUILD_STATIC=ON -DM_CORE_GB=ON -DM_CORE_GBA=ON \
    -DUSE_PNG=ON -DUSE_ZLIB=ON -DUSE_FFMPEG=OFF -DUSE_LIBZIP=OFF -DUSE_MINIZIP=OFF -DUSE_SQLITE3=ON -DUSE_ELF=OFF \
    -DUSE_LZMA=OFF -DUSE_EDITLINE=OFF -DUSE_DISCORD_RPC=OFF -DUSE_EPOXY=OFF -DENABLE_SCRIPTING=OFF \
    -DUSE_GDB_STUB=OFF -DUSE_DEBUGGERS=OFF -DBUILD_GL=ON -DBUILD_GLES2=OFF -DBUILD_GLES3=OFF
cmake --build "$WORK/build" -j"$(sysctl -n hw.ncpu 2>/dev/null || echo 4)"

APP="$WORK/dist/$APP_NAME.app"
rm -rf "$WORK/dist"
mkdir -p "$WORK/dist"
cp -R "$WORK/build/qt/mGBA.app" "$APP"
PLIST="$APP/Contents/Info.plist"
/usr/libexec/PlistBuddy -c "Set :CFBundleIdentifier $BUNDLE_ID" "$PLIST"
/usr/libexec/PlistBuddy -c "Set :CFBundleName $APP_NAME" "$PLIST"
/usr/libexec/PlistBuddy -c "Delete :CFBundleDisplayName" "$PLIST" 2>/dev/null || true
/usr/libexec/PlistBuddy -c "Add :CFBundleDisplayName string $APP_NAME" "$PLIST"
"$QT5/bin/macdeployqt" "$APP"

# macdeployqt が 入れ忘れる 部品（@rpath で 呼ばれる libbrotlicommon など）を Homebrew から 補い、
# .app の 中の すべての 部品が .app の 中か macOS の ものだけを 指すように する
FW="$APP/Contents/Frameworks"
macho_files() { find "$APP/Contents" -type f \( -name "*.dylib" -o -perm -u+x \) -exec sh -c 'file "$1" | grep -q Mach-O && echo "$1"' _ {} \; ; }
fix_deps() {
    changed=1
    while [ "$changed" = 1 ]; do
        changed=0
        for f in $(macho_files); do
            for dep in $(otool -L "$f" | tail -n +2 | awk '{print $1}'); do
                case "$dep" in
                    @rpath/*.dylib|/opt/homebrew/*.dylib) name=$(basename "$dep") ;;
                    *) continue ;;
                esac
                [ "$(otool -D "$f" | tail -n +2)" = "$dep" ] && continue   # 自分の 名前
                if [ ! -f "$FW/$name" ]; then
                    src=$(ls /opt/homebrew/lib/"$name" 2>/dev/null || true)
                    [ -n "$src" ] || { echo "見つからない 部品: $name（$f が 使う）" >&2; exit 1; }
                    cp -L "$src" "$FW/$name"
                    chmod u+w "$FW/$name"
                    install_name_tool -id "@executable_path/../Frameworks/$name" "$FW/$name" 2>/dev/null
                    changed=1
                fi
                case "$dep" in
                    /opt/homebrew/*) install_name_tool -change "$dep" "@executable_path/../Frameworks/$name" "$f" 2>/dev/null; changed=1 ;;
                esac
            done
        done
    done
}
check_deps() {
    bad=0
    for f in $(macho_files); do
        for dep in $(otool -L "$f" | tail -n +2 | awk '{print $1}'); do
            [ "$(otool -D "$f" | tail -n +2)" = "$dep" ] && continue
            case "$dep" in
                /System/*|/usr/lib/*) ;;
                @executable_path/../Frameworks/*) [ -e "$FW/${dep#@executable_path/../Frameworks/}" ] || { echo "無い: $dep（$f）" >&2; bad=1; } ;;
                @rpath/*) n="${dep#@rpath/}"; [ -e "$FW/$n" ] || { echo "無い: $dep（$f）" >&2; bad=1; } ;;
                *) echo "外を 指して いる: $dep（$f）" >&2; bad=1 ;;
            esac
        done
    done
    return $bad
}
fix_deps
check_deps || { echo ".app の 部品が そろって いません" >&2; exit 1; }
codesign --force --deep -s - "$APP"
echo "できました: $(pwd)/$APP"
