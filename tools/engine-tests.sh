#!/bin/bash
# Builds and runs the engine tests (tests/ChordTests.cpp, EngineTests.cpp, TopLineTests.cpp) on Linux
# with g++, without the plugin, the UI or Visual Studio. For Claude's sandbox: about a
# minute the first time, 30 seconds after that. The full test suite still runs on Windows.
#
#   tools/engine-tests.sh            run every engine test
#   tools/engine-tests.sh "[chords]" pass Catch2 arguments through
set -u
REPO="$(cd "$(dirname "$0")/.." && pwd)"
CACHE="${MM_TEST_CACHE:-$HOME/.melodymaker-engine-tests}"
mkdir -p "$CACHE/shim/catch2"
cd "$CACHE"

D="-DJUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1 -DJUCE_USE_CURL=0 -DJUCE_WEB_BROWSER=0 -DJUCE_STANDALONE_APPLICATION=1 -DJUCE_MODULE_AVAILABLE_juce_core=1 -DJUCE_DONT_DECLARE_PROJECTINFO=1 -DNDEBUG=1"
CATCH="$REPO/Builds/_deps/catch2-src/extras"
[ -f "$CATCH/catch_amalgamated.cpp" ] || { echo "Catch2 isn't downloaded yet: run a Windows build (build.cmd) once first."; exit 1; }

# One-off: Catch2 and juce_core, compiled once and kept in the cache
if [ ! -f catch.o ]; then
    cp "$CATCH/catch_amalgamated.hpp" "$CATCH/catch_amalgamated.cpp" .
    printf '#pragma once\n#include "catch_amalgamated.hpp"\n' > shim/catch2/catch_test_macros.hpp
    g++ -std=c++20 -O0 -c catch_amalgamated.cpp -I . -o catch.o || exit 1
fi
if [ ! -f juce_core.o ]; then
    g++ -std=c++20 -O0 -w $D -I "$REPO/JUCE/modules" -c "$REPO/JUCE/modules/juce_core/juce_core.cpp" -o juce_core.o || exit 1
    g++ -std=c++20 -O0 -w $D -I "$REPO/JUCE/modules" -c "$REPO/JUCE/modules/juce_core/juce_core_CompilationTime.cpp" -o comptime.o || exit 1
fi

# Params.h needs juce_audio_processors; the tests only need its lists, so use a copy without createLayout
python3 - "$REPO/source/Params.h" shim/Params.h <<'PY'
import pathlib, sys
src = pathlib.Path(sys.argv[1]).read_text()
src = src.replace("#include <juce_audio_processors/juce_audio_processors.h>", "#include <juce_core/juce_core.h>")
start = src.find("inline juce::AudioProcessorValueTreeState::ParameterLayout createLayout")
if start >= 0:
    depth, i = 0, src.index("{", start)
    for j in range(i, len(src)):
        depth += {"{": 1, "}": -1}.get(src[j], 0)
        if depth == 0:
            break
    src = src[:start] + src[j + 1:]
pathlib.Path(sys.argv[2]).write_text(src)
PY

W="-Wall -Wextra -Wshadow -Wno-unknown-pragmas -Wno-missing-field-initializers"
objs=()
for f in "$REPO/source/ChordEngine.cpp" "$REPO/source/MelodyEngine.cpp" "$REPO/source/TopLine.cpp" "$REPO/tests/ChordTests.cpp" "$REPO/tests/EngineTests.cpp" "$REPO/tests/TopLineTests.cpp"; do
    o="$(basename "$f" .cpp).o"
    rm -f "$o"
    g++ -std=c++20 -O1 $W $D -I shim -I "$REPO/source" -I "$REPO/JUCE/modules" -I . -c "$f" -o "$o" 2> "$o.log"
    grep -E "(source|tests)/.*(error|warning)" -A4 "$o.log" | head -40
    [ -f "$o" ] || { echo "Compile failed: $f"; exit 1; }
    objs+=("$o")
done

g++ -no-pie -o engine-tests "${objs[@]}" catch.o juce_core.o comptime.o -lpthread -ldl -lrt -lz || exit 1
./engine-tests "$@"
