#!/usr/bin/env bash
set -euo pipefail
root=$(cd "$(dirname "$0")/../.." && pwd)
cd "$root"
sd=1204a2d4cdebe9aae012d1e06a61e5e0a978e1c1
gg=f0ac7d87039573d032db5382e3d211127eac7ea2
rm -rf vendor/sdcpp-hexagon
mkdir -p vendor/sdcpp-hexagon
curl -fL --retry 3 "https://codeload.github.com/happyyzy/stable-diffusion.cpp/tar.gz/$sd" | tar xz --strip-components=1 -C vendor/sdcpp-hexagon
mkdir -p vendor/sdcpp-hexagon/ggml
curl -fL --retry 3 "https://codeload.github.com/happyyzy/ggml/tar.gz/$gg" | tar xz --strip-components=1 -C vendor/sdcpp-hexagon/ggml
# Packaging-only change: isolate image-engine DSP ABI from the chat engine.
python3 - <<'PY'
from pathlib import Path
p=Path('vendor/sdcpp-hexagon/ggml/src/ggml-hexagon/ggml-hexagon.cpp')
s=p.read_text(); a='file:///libggml-htp-v%u.so'; b='file:///libggml-htp-img-v%u.so'
assert s.count(a)==1
p.write_text(s.replace(a,b))
PY
printf 'happyyzy sdcpp=%s\nggml=%s\npatch=isolated-image-DSP-library-name-only\n' "$sd" "$gg" > vendor/sdcpp-hexagon/HAPPY_PROVENANCE.txt
cat vendor/sdcpp-hexagon/HAPPY_PROVENANCE.txt
