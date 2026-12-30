#!/bin/bash
# Compiles every shader as OpenGL ES 3 with the NDK's glslc, so mistakes show up before a phone does.
cd "$(dirname "$0")/../assets/shaders" || exit 1
SDK="${ANDROID_HOME:-$LOCALAPPDATA/Android/Sdk}"; GLSLC=$(ls -d "$SDK"/ndk/*/shader-tools/windows-x86_64/glslc.exe | tail -1); T=$(mktemp -d); bad=0
head='#version 310 es
precision highp float;
precision highp int;
precision highp sampler2D;'
for f in *.vs *.fs; do for lite in "" "#define LITE"; do # LITE: the short versions for weak phones
  [ -n "$lite" ] && ! grep -q "ifdef LITE" "$f" && continue
  st=$([ "${f##*.}" = vs ] && echo vertex || echo fragment); { echo "$head"; echo "$lite"; cat common.glsl; echo; echo "#line 1"; cat "$f"; } > "$T/$f.txt"
  "$GLSLC" -fshader-stage=$st --target-env=opengl -fauto-map-locations -fauto-bind-uniforms -x glsl -o "$T/out" "$(cygpath -m "$T/$f.txt")" > "$T/log" 2>&1 || { bad=1; echo "== $f $lite"; grep -v "^$" "$T/log" | sed 's/.*\.txt://' | head -${1:-12}; }
done; done
rm -r "$T"; [ $bad = 0 ] && echo "all shaders are valid OpenGL ES 3"; exit $bad
