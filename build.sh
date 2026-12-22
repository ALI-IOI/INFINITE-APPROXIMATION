#!/usr/bin/env bash
# build.sh - compiles the C++ code to WebAssembly with Emscripten.
#
# Needs Emscripten (once):
#   git clone https://github.com/emscripten-core/emsdk.git
#   cd emsdk && ./emsdk install 7.0.0 && ./emsdk activate 7.0.0 && source ./emsdk_env.sh
#
# Output (committed, served by GitHub Pages next to index.html):
#   web/ortho.js    small loader made by Emscripten
#   web/ortho.wasm  the C++ engine
# The page (index.html + web/app.js) runs the engine in a Web Worker (web/worker.js),
# so a slow calculation never freezes the page.
set -e
cd "$(dirname "$0")"

em++ src/*.cpp -std=c++17 -Os -fexceptions \
  -sEXPORTED_FUNCTIONS=_ask -sEXPORTED_RUNTIME_METHODS=ccall \
  -sALLOW_MEMORY_GROWTH=1 -sENVIRONMENT=worker -sMODULARIZE=1 -sEXPORT_NAME=createOrthoModule \
  -sMIN_SAFARI_VERSION=150000 -sMIN_CHROME_VERSION=85 -sMIN_FIREFOX_VERSION=79 \
  -o web/ortho.js

node offline.mjs   # the offline copy has to know the new engine

echo "wrote web/ortho.js ($(wc -c < web/ortho.js) bytes) and web/ortho.wasm ($(wc -c < web/ortho.wasm) bytes)"
