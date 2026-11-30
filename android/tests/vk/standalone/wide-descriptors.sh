#!/usr/bin/env bash
# SPDX-License-Identifier: Apache-2.0
# Copyright 2026 S2Arm contributors
# 门禁间接：android/tests/vk/run.sh 默认档按 standalone/*.sh 通配逐个跑
set -euo pipefail
repo=$(cd "$(dirname "$0")/../../../.." && pwd)
out="$repo/build/vk-wide-descriptors"
mkdir -p "$out"
: "${S2A_LAVAPIPE_ICD:?lavapipe required}" "${S2A_VK_LAYER_DIR:?validation required}"
python3 - "$out" <<'PY'
from pathlib import Path
import sys

out = Path(sys.argv[1])
vertex = list(range(12))
fragment = [0, *range(12, 41)]

def uniforms(indices):
    return "\n".join(
        f"layout(set=0,binding={128+2*i},std140) uniform Input{i} {{ uint value; }} input{i};"
        for i in indices
    )

def values(indices):
    return " + ".join(f"input{i}.value" for i in indices)

(out / "wide.vert").write_text(
    "#version 450\nlayout(location=0) in vec4 position;\n"
    "layout(location=0) flat out uint subtotal;\n"
    + uniforms(vertex)
    + f"\nvoid main() {{ gl_Position = position; subtotal = {values(vertex)}; }}\n"
)
(out / "wide.frag").write_text(
    "#version 450\nlayout(location=0) flat in uint subtotal;\n"
    "layout(location=0) out vec4 color;\n"
    + uniforms(fragment)
    + f"\nvoid main() {{ uint total = subtotal + {values(fragment)}; "
    "color = vec4(float(total % 255u), float(input40.value), 0.0, 255.0) / 255.0; }\n"
)
(out / "wide.comp").write_text(
    "#version 450\nlayout(local_size_x=1) in;\n"
    "layout(set=0,binding=101) uniform sampler pointSampler;\n"
    "layout(set=0,binding=103,std430) buffer Output { uint value; } result;\n"
    + "".join(f"layout(set=0,binding={2*i}) uniform texture2D image{i}[2];\n" for i in range(39))
    + "void main() {\n    result.value = "
    + " + ".join(
        f"uint(round(texelFetch(sampler2D(image{i}[0], pointSampler), ivec2(0), 0).r * 255.0))"
        for i in range(39)
    )
    + ";\n}\n"
)
PY
for stage in vert frag comp; do
    "${GLSLC:-glslc}" --target-env=vulkan1.1 "$out/wide.$stage" -o "$out/wide.$stage.spv"
done
inc=()
for dir in android/tests/vkhost build/c883-ndk graphics/nvn graphics/nvn/replay graphics/nvn/gfx/nvn \
           graphics/nvn/gfx/nvn/include android/native android/native/nvn android/native/direct runtime/include; do
    inc+=(-I "$repo/$dir")
done
src=()
for file in android/tests/vk/t_wide_descriptors.c android/native/nvn/backend_vulkan.c \
            android/native/nvn/nvn_pipe_flight.c android/native/nvn/nvn_vk_pipe_once.c \
            android/native/direct/vk_device.c android/native/direct/gs_path.c android/native/capprobe/capprobe_host.c \
            android/native/nvn/nvn_vk_format.c graphics/nvn/gfx/nvn/nvn_fmt_expand.c graphics/nvn/replay/nvn_unimpl.c \
            android/native/nvn/nvn_vk_bcdec.c android/native/nvn/nvn_vk_driver_cache.c android/native/direct/sha256.c; do
    src+=("$repo/$file")
done
cc -D_POSIX_C_SOURCE=200809L -std=c11 -O1 -g -Wall -Wextra -Werror -Wno-unused-parameter \
    -ffunction-sections -fdata-sections -DS2A_ANDROID_VK_BACKEND_NVN_VK=1 "${inc[@]}" "${src[@]}" \
    -Wl,--gc-sections -Wl,--wrap=vkAllocateDescriptorSets -Wl,--wrap=vkGetPhysicalDeviceFormatProperties \
    -Wl,--wrap=vkCreatePipelineCache -Wl,--wrap=vkGetPipelineCacheData \
    -Wl,--wrap=vkCreateGraphicsPipelines -Wl,--wrap=vkCreateComputePipelines -lvulkan -lpthread -lm -o "$out/test"
export VK_DRIVER_FILES="$S2A_LAVAPIPE_ICD" VK_LAYER_PATH="$S2A_VK_LAYER_DIR"
export VK_INSTANCE_LAYERS=VK_LAYER_KHRONOS_validation VK_LAYER_ENABLES=VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT
for memo in 1 0; do
    log="$out/memo-$memo.log"
    S2A_TEST_DESC_MEMO=$memo timeout 120 "$out/test" "$out" 2>&1 | tee "$log"
    grep -q 'device: llvmpipe' "$log"
    grep -q '^wide descriptor graphics + compute failures=0$' "$log"
    if grep -E 'Validation Error|VUID-|SYNC-HAZARD-' "$log"; then exit 1; fi
done
