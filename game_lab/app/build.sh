#!/bin/sh
set -eu
APP_ROOT=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
LAB_ROOT=$(CDPATH= cd -- "$APP_ROOT/.." && pwd)
REPO_ROOT=$(CDPATH= cd -- "$LAB_ROOT/.." && pwd)

BUILD_DIR="${EMPEROR_BUILD_DIR:-$LAB_ROOT/build}"
case "$BUILD_DIR" in /*) ;; *) echo "EMPEROR_BUILD_DIR must be absolute" >&2; exit 2 ;; esac
APP_BUNDLE="$BUILD_DIR/EmperorApp.app"
MAIN_SOURCE="$APP_ROOT/main.mm"
BINARY="$BUILD_DIR/EmperorApp.bin"
if [ "${1:-}" = "--shovel-resource-test" ]; then
    shift
    mkdir -p "$BUILD_DIR"
    /usr/bin/clang++ -std=c++17 -Wall -Wextra -Werror -O1 -g \
        -fsanitize=undefined -fno-sanitize-recover=all \
        "$APP_ROOT/original_shovel_resource_tests.cpp" -o "$BUILD_DIR/original-shovel-resource-tests"
    exec "$BUILD_DIR/original-shovel-resource-tests" "$@"
elif [ "${1:-}" = "--campaign-window-test" ]; then
    shift
    if [ -z "${EMPEROR_GAMEDATA_ROOT:-}" ]; then echo "SKIP: EMPEROR_GAMEDATA_ROOT unset"; exit 0; fi
    MAIN_SOURCE="$APP_ROOT/campaign_window_tests.mm"
    BINARY="$BUILD_DIR/campaign-window-tests"
elif [ "${1:-}" = "--road-window-test" ]; then
    shift
    if [ -z "${EMPEROR_GAMEDATA_ROOT:-}" ]; then echo "SKIP: EMPEROR_GAMEDATA_ROOT unset"; exit 0; fi
    MAIN_SOURCE="$APP_ROOT/original_road_window_tests.mm"
    BINARY="$BUILD_DIR/original-road-window-tests"
elif [ "${1:-}" = "--playable-ui-window-test" ]; then
    shift
    if [ -z "${EMPEROR_GAMEDATA_ROOT:-}" ]; then echo "SKIP: EMPEROR_GAMEDATA_ROOT unset"; exit 0; fi
    MAIN_SOURCE="$APP_ROOT/playable_ui_window_tests.mm"
    BINARY="$BUILD_DIR/playable-ui-window-tests"
elif [ -e "$APP_BUNDLE" ]; then echo "Use a fresh build directory; bundle already exists" >&2; exit 2; fi

mkdir -p "$BUILD_DIR"

echo "Compiling EmperorApp binary..."
OBJ_DIR="$BUILD_DIR/.objs-$$"
mkdir -p "$OBJ_DIR"
JOBS=$(/usr/sbin/sysctl -n hw.ncpu 2>/dev/null || echo 8)
case "$JOBS" in ''|*[!0-9]*) JOBS=8 ;; esac
if [ "$JOBS" -gt 12 ]; then JOBS=12; fi
if [ "$JOBS" -lt 1 ]; then JOBS=1; fi

IDX=0
OBJS=""
PIDS=""
ACTIVE=0
COMPILE_FAILED=0

for SRC in \
    "$MAIN_SOURCE" \
    "$APP_ROOT/native_metal_display.mm" \
    "$LAB_ROOT/metal_scene_renderer/metal_scene_renderer.mm" \
    "$APP_ROOT/av_audio_backend.mm" \
    "$APP_ROOT/map_surface.cpp" \
    "$APP_ROOT/map_surface_preview.cpp" \
    "$APP_ROOT/city_playback.cpp" \
    "$LAB_ROOT/map_reference.cpp" \
    "$LAB_ROOT/original_terrain.cpp" \
    "$LAB_ROOT/original_ground.cpp" \
    "$LAB_ROOT/app_media.cpp" \
    "$LAB_ROOT/app_pak.cpp" \
    "$LAB_ROOT/original_pak.cpp" \
    "$LAB_ROOT/original_save.cpp" \
    "$LAB_ROOT/movie_session.mm" \
    "$LAB_ROOT/candidate_import.cpp" \
    "$LAB_ROOT/sg3.cpp" \
    "$LAB_ROOT/original_map.cpp" \
    "$REPO_ROOT/file_io/src/strict_zlib.cpp" \
    "$REPO_ROOT/file_io/src/framed_reader.cpp" \
    "$LAB_ROOT/emperor_assets.mm" \
    "$LAB_ROOT/wav_pcm.cpp" \
    "$LAB_ROOT/asset_pixels.cpp" \
    "$LAB_ROOT/resource_root.cpp" \
    "$REPO_ROOT/surface_lab/surface.cpp" \
    "$REPO_ROOT/stream_lab/movie_io.mm" \
    "$REPO_ROOT/stream_lab/presenter.cpp" \
    "$REPO_ROOT/video_lab/stream.cpp" \
    "$REPO_ROOT/metal_lab/backend.mm" \
    "$REPO_ROOT/audio_lab/audio.cpp" \
    "$REPO_ROOT/media_demo/controller.cpp"
do
    IDX=$((IDX + 1))
    OBJ=$(printf '%s/unit_%02d.o' "$OBJ_DIR" "$IDX")
    OBJS="$OBJS $OBJ"
    /usr/bin/clang++ -std=c++17 -fobjc-arc -fno-modules -O2 -mmacosx-version-min=15.0 \
        -Wall -Wextra -Werror \
        -I"$REPO_ROOT" -I"$REPO_ROOT/media_demo" -I"$REPO_ROOT/file_io/include" \
        -c "$SRC" -o "$OBJ" &
    PIDS="$PIDS $!"
    ACTIVE=$((ACTIVE + 1))
    if [ "$ACTIVE" -ge "$JOBS" ]; then
        for PID in $PIDS; do
            if ! wait "$PID"; then COMPILE_FAILED=1; fi
        done
        PIDS=""
        ACTIVE=0
        if [ "$COMPILE_FAILED" -ne 0 ]; then rm -rf "$OBJ_DIR"; exit 1; fi
    fi
done

for PID in $PIDS; do
    if ! wait "$PID"; then COMPILE_FAILED=1; fi
done
if [ "$COMPILE_FAILED" -ne 0 ]; then rm -rf "$OBJ_DIR"; exit 1; fi

# shellcheck disable=SC2086
/usr/bin/clang++ -mmacosx-version-min=15.0 \
    $OBJS \
    -framework AppKit -framework Foundation -framework AVFoundation \
    -framework AudioToolbox -framework CoreMedia -framework CoreVideo \
    -framework ImageIO -framework CoreGraphics \
    -framework Metal -framework QuartzCore \
    -lz \
    -o "$BINARY"
rm -rf "$OBJ_DIR"

if [ "$MAIN_SOURCE" = "$APP_ROOT/campaign_window_tests.mm" ] ||
   [ "$MAIN_SOURCE" = "$APP_ROOT/original_road_window_tests.mm" ] ||
   [ "$MAIN_SOURCE" = "$APP_ROOT/playable_ui_window_tests.mm" ]; then
    exec "$BINARY" "$@"
fi

echo "Packaging EmperorApp.app bundle..."
mkdir -p "$APP_BUNDLE/Contents/MacOS" "$APP_BUNDLE/Contents/Resources/SelfAuthoredData"
mv "$BUILD_DIR/EmperorApp.bin" "$APP_BUNDLE/Contents/MacOS/EmperorApp"
cp "$APP_ROOT/Info.plist" "$APP_BUNDLE/Contents/Info.plist"
cp "$REPO_ROOT/LICENSE" "$APP_BUNDLE/Contents/Resources/LICENSE"
cp "$REPO_ROOT/THIRD_PARTY_NOTICES.md" "$APP_BUNDLE/Contents/Resources/THIRD_PARTY_NOTICES.md"
cp "$REPO_ROOT/README.md" "$APP_BUNDLE/Contents/Resources/README.md"
printf 'APPL????' > "$APP_BUNDLE/Contents/PkgInfo"

for asset in SelfAuthoredIcon.jpg TitleBackdrop.jpg VictoryBanner.jpg; do
    if [ -f "$APP_ROOT/assets/$asset" ]; then
        cp "$APP_ROOT/assets/$asset" "$APP_BUNDLE/Contents/Resources/SelfAuthoredData/$asset"
    fi
done

if [ "${EMPEROR_APP_ICON_SOURCE:-}" = "none" ]; then
    echo "EMPEROR_APP_ICON_SOURCE=none; building without an app icon."
    /usr/bin/plutil -remove CFBundleIconFile "$APP_BUNDLE/Contents/Info.plist" 2>/dev/null || true
else
    if [ "${EMPEROR_APP_ICON_SOURCE:-}" = "original" ]; then
        ICON_SOURCE="$REPO_ROOT/GameData/Dragon.ico"
    elif [ -n "${EMPEROR_APP_ICON_SOURCE:-}" ]; then
        ICON_SOURCE="$EMPEROR_APP_ICON_SOURCE"
    elif [ -f "$APP_ROOT/assets/SelfAuthoredIcon.jpg" ]; then
        ICON_SOURCE="$APP_ROOT/assets/SelfAuthoredIcon.jpg"
    else
        ICON_SOURCE="$REPO_ROOT/GameData/Dragon.ico"
    fi

    if [ -f "$ICON_SOURCE" ]; then
        echo "Generating AppIcon.icns from $ICON_SOURCE..."
        /usr/bin/python3 -I -B "$REPO_ROOT/scripts/create_app_icon.py" \
            --source "$ICON_SOURCE" \
            --output "$APP_BUNDLE/Contents/Resources/AppIcon.icns"
    elif [ -n "${EMPEROR_APP_ICON_SOURCE:-}" ]; then
        echo "EMPEROR_APP_ICON_SOURCE is not a file: $ICON_SOURCE" >&2
        exit 2
    else
        echo "No icon source found; building without an app icon."
        /usr/bin/plutil -remove CFBundleIconFile "$APP_BUNDLE/Contents/Info.plist" 2>/dev/null || true
    fi
fi

/usr/bin/python3 -I -B "$APP_ROOT/build_provenance.py" "$APP_BUNDLE"

BUNDLE_GAMEDATA="${EMPEROR_BUNDLE_GAMEDATA:-}"
if [ -z "$BUNDLE_GAMEDATA" ] && [ -d "$REPO_ROOT/GameData" ]; then
    BUNDLE_GAMEDATA="$REPO_ROOT/GameData"
fi
if [ -n "$BUNDLE_GAMEDATA" ] && [ "$BUNDLE_GAMEDATA" != "none" ]; then
    if [ ! -d "$BUNDLE_GAMEDATA" ]; then echo "EMPEROR_BUNDLE_GAMEDATA is not a directory: $BUNDLE_GAMEDATA" >&2; exit 2; fi
    echo "Bundling local GameData into app Resources..."
    /bin/cp -cR "$BUNDLE_GAMEDATA" "$APP_BUNDLE/Contents/Resources/GameData" 2>/dev/null || /usr/bin/ditto "$BUNDLE_GAMEDATA" "$APP_BUNDLE/Contents/Resources/GameData"
fi

echo "Signing EmperorApp bundle..."
/usr/bin/codesign --force --sign - --timestamp=none "$APP_BUNDLE"

echo "Build complete: $APP_BUNDLE"
