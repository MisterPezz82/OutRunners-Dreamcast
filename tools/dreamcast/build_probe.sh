#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
cd "$ROOT"
mkdir -p build/dreamcast-host
TOOL="${1:-asset-probe}"
case "$TOOL" in
    asset-probe) ENTRY="tools/dreamcast/asset_probe.c" ;;
    test-stream-media) ENTRY="tools/dreamcast/test_stream_media.c" ;;
    splash-frames) ENTRY="" ;;    # (the headless game with the draw-list tools: the loading screen's pictures)
    *) echo "Unknown tool: $TOOL" >&2; exit 2 ;;
esac
EXTRA=()
if [[ "$TOOL" == splash-frames ]]; then
    SOURCES=("ports/headless/main.c" "ports/dreamcast/pvr/drawlist.c" "ports/dreamcast/pvr/render_emit.c" "tools/dreamcast/drawlist_check.c")
    EXTRA=(-DDL_CHECK)
else
    SOURCES=("$ENTRY" "ports/dreamcast/page_cache.c" "ports/dreamcast/stream_media.c")
fi
for f in src/*.c src/*/*.c; do
    [[ -f "$f" ]] && SOURCES+=("$f")
done
for f in machine io script memory_census tasks video workers video_layer sound_program sound_schedule sound_requests \
         sound_layer sampler game game_sound game_tests video_devices devices layer_memories assets assets_media assets_midi \
         assets_pack json png inflate; do
    SOURCES+=("runtime/src/$f.c")
done
cc -O2 -std=gnu11 -fno-strict-aliasing -Wno-stringop-overflow "${EXTRA[@]}" -I runtime/include -I src -I src/sound -o "build/dreamcast-host/$TOOL" "${SOURCES[@]}" -lm -pthread
echo "build/dreamcast-host/$TOOL"
