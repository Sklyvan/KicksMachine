#!/bin/sh
# usage: run.sh gen|analyze [preset-stem ...]   (run from the worktree root)
# gen: regenerate plugin/presets/*_01.json and the README rows from designs.py (canonical form via presettool)
# presettool.exe (beside this script) is built from presettool.cpp against a clang Release build:
#   clang++ -std=c++20 -O2 -DNDEBUG -Iplugin/Source -Ibuild-clang/_deps/xsimd-src/include -Ibuild-clang/_deps/xxhash-src \
#     presettool.cpp build-clang/plugin/Source/engine/libkm_engine.a build-clang/plugin/Source/dsp/libkm_dsp.a -o presettool.exe
# check: python check_args.py presettool.exe build-clang/render_cli/render_cli.exe plugin/presets/*_01.json
# analyze: render F#1 and F1 (Uptempo F#2 and F2), reference and live, and compare with data/targets
S="$(cd "$(dirname "$0")" && pwd)"
TC="$(cd ../../../.toolchains/llvm-mingw-20261202-ucrt-x86_64/bin && pwd)"
export PATH="$TC:$PATH"
PY=../../../tools/.venv/Scripts/python.exe
export PYTHONPATH="$(pwd)/tools"
mode=$1; shift
if [ "$mode" = gen ]; then
  rm -rf "$S/partial"
  $PY "$S/gen_presets.py" "$S/partial" "$S/designs.py" plugin/presets/README.md || exit 1
  for f in euphoric raw zaag gabber frenchcore uptempo; do
    "$S/presettool.exe" "$S/partial/${f}_01.json" "plugin/presets/${f}_01.json" > "$S/graph_${f}.txt" || { echo "presettool failed $f"; cat "$S/graph_${f}.txt"; exit 1; }
  done
  exit 0
fi
mkdir -p renders/milestone
for f in "$@"; do
  case $f in euphoric) bpm=150;; raw) bpm=160;; zaag) bpm=160;; gabber) bpm=175;; frenchcore) bpm=200;; uptempo) bpm=200;; esac
  case $f in uptempo) notes="${NOTES_UP:-F#2 F2}";; *) notes="${NOTES:-F#1 F1}";; esac
  echo "=== $f"
  "$S/presettool.exe" "plugin/presets/${f}_01.json"
  files=""
  for n in $notes; do
    for q in ${QUALS:-reference live}; do
      o="renders/milestone/${f}_01_${n}_${q}.wav"
      build-clang/render_cli/render_cli.exe --preset "plugin/presets/${f}_01.json" --note "$n" --bpm $bpm --quality $q --out "$o" > /dev/null || echo "render failed $o"
      files="$files $o"
    done
  done
  $PY "$S/analyze_renders.py" $f $bpm $files
done
