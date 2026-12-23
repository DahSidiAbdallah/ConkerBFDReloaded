#!/usr/bin/env bash
# Writes the changes made in the Windows build's libraries back to the last patch of each (the effects' and the
# menus' fixes), against ~/.cache/conker_base (upstream with the patches before them).
W=/mnt/c/ConkerRecompWin/deps; B=~/.cache/conker_base; P="$(cd "$(dirname "$0")/../.." && pwd)/patches"
make_patch() { # base dep patch files...
  local b=$1 d=$2 o=$3; shift 3; : > "$o"
  for f in "$@"; do local old="a/$f"; [ -f "$b/$f" ] || old=/dev/null
    diff -u --label "$old" --label "b/$f" <(tr -d '\r' < "$( [ -f "$b/$f" ] && echo "$b/$f" || echo /dev/null )") <(tr -d '\r' < "$d/$f") >> "$o"; done; echo "$(basename $o): $(grep -c '^+++' $o) files"; }
rt64=(CMakeLists.txt src/gbi/rt64_gbi_f3dex2cbfd.cpp src/shared/rt64_f3d_defines.h src/hle/rt64_workload_queue.cpp src/render/rt64_conker_effects.cpp src/render/rt64_conker_effects.h src/render/rt64_descriptor_sets.h
  src/render/rt64_framebuffer_renderer.cpp src/render/rt64_framebuffer_renderer.h src/render/rt64_framebuffer_renderer_call.h src/render/rt64_shader_library.cpp
  src/render/rt64_shader_library.h src/shaders/ConkerEffectsPS.hlsl src/shaders/ConkerReflectionVS.hlsl src/shaders/ConkerShadowVS.hlsl src/shared/rt64_conker_effects.h)
make_patch $B/rt64 $W/rt64 $P/rt64_effects.patch "${rt64[@]}"
rf=(recompinput/src/input_state.cpp recompinput/src/input_events.cpp recompui/src/base/ui_state.cpp recompui/include/recompui/recompui.h $(grep '^+++ b/' $P/recompfrontend_fixes.patch | sed 's#+++ b/##;s/\t.*//'))
make_patch $B/rf $W/RecompFrontend $P/recompfrontend_fixes.patch $(printf '%s\n' "${rf[@]}" | sort -u)
