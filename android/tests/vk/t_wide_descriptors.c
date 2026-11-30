// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 S2Arm contributors
#define main backend_suite_main
#include "t_backend_vk.c"
#undef main

enum { GRAPHICS_BINDINGS = 41, VERTEX_BINDINGS = 12, FRAGMENT_BINDINGS = 30, POOL_IMAGES = 39 };

static void wide_graphics(const char *dir) {
    nvn_gpu_layout_ent vertex[VERTEX_BINDINGS] = {0}, fragment[FRAGMENT_BINDINGS] = {0};
    for (uint16_t i = 0; i < VERTEX_BINDINGS; i++)
        vertex[i] = (nvn_gpu_layout_ent){.binding = 128 + 2 * i, .cls = NVN_GPU_RES_UBO,
            .access = NVN_GPU_ACC_R, .count = 1, .stages = 1u << NVN_GPU_SH_VS};
    for (uint16_t i = 0; i < FRAGMENT_BINDINGS; i++)
        fragment[i] = (nvn_gpu_layout_ent){.binding = i == 0 ? 128 : 150 + 2 * i,
            .cls = NVN_GPU_RES_UBO, .access = NVN_GPU_ACC_R, .count = 1, .stages = 1u << NVN_GPU_SH_FS};
    const nvn_gpu_layout vertex_layout = {.ent = vertex, .nent = VERTEX_BINDINGS};
    const nvn_gpu_layout fragment_layout = {.ent = fragment, .nent = FRAGMENT_BINDINGS};
    nvn_gpu_shader vs = load_one_shader(dir, "wide.vert", NVN_GPU_SH_VS, &vertex_layout);
    nvn_gpu_shader fs = load_one_shader(dir, "wide.frag", NVN_GPU_SH_FS, &fragment_layout);
    if (!vs || !fs) goto release_shaders;

    nvn_gpu_pipe_desc desc;
    fill_gpipe_desc(&desc, vs, fs, 0);
    nvn_gpu_pipe pipe = NULL;
    nvn_gpu_err err = {0};
    uint32_t *limit = &g_dev.properties.limits.maxDescriptorSetUniformBuffers;
    const uint32_t actual = *limit;
    CHECK(actual >= GRAPHICS_BINDINGS, "wide descriptor fixture needs 41 uniform buffers per pipeline layout");
    if (actual < GRAPHICS_BINDINGS) goto release_shaders;
    *limit = GRAPHICS_BINDINGS - 1;
    nvn_gpu_rc r = nvn_gpu_pipe_get(&desc, NVN_GPU_PIPE_SYNC, &pipe, &err);
    CHECK(r.code == NVN_GPU_E_UNSUPPORTED && !pipe && strstr(err.why, "maxDescriptorSetUniformBuffers"),
          "41 distinct graphics bindings exceed device limit 40: %d %s", r.code, err.why);
    // Binding 128 is shared by VS and FS. Count it only once for the whole layout.
    *limit = GRAPHICS_BINDINGS;
    r = nvn_gpu_pipe_get(&desc, NVN_GPU_PIPE_SYNC, &pipe, &err);
    *limit = actual;
    CHECK(OK(r) && pipe, "41 distinct graphics bindings fit device limit 41: %d %s", r.code, err.why);
    if (!OK(r) || !pipe) goto release_shaders;

    uint32_t data[GRAPHICS_BINDINGS][64] = {{0}};
    for (uint32_t i = 0; i < GRAPHICS_BINDINGS; i++) data[i][0] = i + 1;
    struct c208_env io = {0};
    io.ba = make_buf(sizeof data, NVN_GPU_MEM_SHARED, data);
    io.vb = full_vb();
    io.out = make_tex(10, 1, NVN_FORMAT_RGBA8, NVN_GPU_TEX_RENDER);
    if (io.out) io.ov = make_view(io.out);
    io.rb = make_buf(64, NVN_GPU_MEM_SHARED, NULL);
    if (io.ba && io.vb && io.ov && io.rb) {
        nvn_gpu_cmd cmd;
        c208_begin(&cmd, &io, pipe);
        c208_pixel_draw(cmd, 0);
        nvn_gpu_binding bindings[FRAGMENT_BINDINGS] = {0};
        for (uint16_t i = 0; i < VERTEX_BINDINGS; i++)
            bindings[i] = (nvn_gpu_binding){.ent = i, .cls = NVN_GPU_RES_UBO,
                .u.b = {io.ba, (uint64_t)i * sizeof data[0], 16}};
        nvn_gpu_bind(cmd, NVN_GPU_SH_VS, bindings, VERTEX_BINDINGS);
        for (uint16_t i = 0; i < FRAGMENT_BINDINGS; i++)
            bindings[i] = (nvn_gpu_binding){.ent = i, .cls = NVN_GPU_RES_UBO,
                .u.b = {io.ba, (i ? (uint64_t)i + 11 : 0) * sizeof data[0], 16}};
        nvn_gpu_bind(cmd, NVN_GPU_SH_FS, bindings, FRAGMENT_BINDINGS);
        c208_draw(cmd);
        // Sum 1..41 plus a second read of 1 from the shared binding: 862 % 255.
        const uint8_t expected[1][4] = {{97, 41, 0, 255}};
        if (c208_finish(cmd, &io, 1, 1, expected, "wide descriptor graphics")) {
            const uint8_t *got = buf_cpu(io.rb);
            printf("wide descriptor graphics: 41 bindings, RGBA=%u/%u/%u/%u\n", got[0], got[1], got[2], got[3]);
        }
    }
    if (io.rb) nvn_gpu_buf_release(io.rb, NULL, NULL);
    if (io.ov) nvn_gpu_view_release(io.ov);
    if (io.out) nvn_gpu_tex_release(io.out);
    if (io.vb) nvn_gpu_buf_release(io.vb, NULL, NULL);
    if (io.ba) nvn_gpu_buf_release(io.ba, NULL, NULL);
release_shaders:
    if (vs) nvn_gpu_shader_release(vs);
    if (fs) nvn_gpu_shader_release(fs);
}

static void wide_compute(const char *dir) {
    nvn_gpu_layout_ent entries[POOL_IMAGES + 2] = {0};
    for (uint16_t i = 0; i < POOL_IMAGES; ++i)
        entries[i] = (nvn_gpu_layout_ent){.binding = 2 * i, .cls = NVN_GPU_RES_TEX, .src_kind = NVN_RB_TEXP,
            .access = NVN_GPU_ACC_R, .count = 2, .stages = 1u << NVN_GPU_SH_CS};
    entries[POOL_IMAGES] = (nvn_gpu_layout_ent){.binding = 101, .cls = NVN_GPU_RES_SAMP, .src_kind = NVN_RB_SAMPP,
        .access = NVN_GPU_ACC_R, .count = 1, .stages = 1u << NVN_GPU_SH_CS};
    entries[POOL_IMAGES + 1] = (nvn_gpu_layout_ent){.binding = 103, .cls = NVN_GPU_RES_SSBO,
        .access = NVN_GPU_ACC_W, .count = 1, .stages = 1u << NVN_GPU_SH_CS};
    const nvn_gpu_layout layout = {.ent = entries, .nent = POOL_IMAGES + 2};
    nvn_gpu_shader shader = NULL;
    nvn_gpu_pipe pipe = mk_cpipe(dir, "wide.comp", &layout, &shader);
    if (!pipe) { if (shader) nvn_gpu_shader_release(shader); return; }

    nvn_gpu_tex texture = make_tex(1, 1, NVN_FORMAT_RGBA8, NVN_GPU_TEX_SAMPLED | NVN_GPU_TEX_CPU_UPLOAD);
    nvn_gpu_view view = texture ? make_view(texture) : NULL;
    const uint32_t zero = 0;
    nvn_gpu_buf output = make_buf(sizeof zero, NVN_GPU_MEM_SHARED, &zero);
    nvn_gpu_err err = {0};
    samp_par params = {0};
    nvn_gpu_samp sampler = NULL;
    nvn_gpu_pool_table image_table = NULL, sampler_table = NULL;
    nvn_gpu_rc r = nvn_gpu_samp_create(&params, &sampler, &err);
    CHECK(OK(r) && sampler, "wide descriptor sampler: %d %s", r.code, err.why);
    if (view && sampler && output) {
        const nvn_gpu_pool_item image = {.state = NVN_GPU_POOL_READY, .resource.view = view};
        const nvn_gpu_pool_desc image_desc = {.kind = NVN_GPU_POOL_IMAGE, .count = 1, .items = &image, .dummy.view = view};
        const nvn_gpu_pool_desc sampler_desc = {.kind = NVN_GPU_POOL_SAMPLER, .dummy.samp = sampler};
        r = nvn_gpu_pool_create(&image_desc, &image_table, &err);
        CHECK(OK(r) && image_table, "wide descriptor image table: %d %s", r.code, err.why);
        r = nvn_gpu_pool_create(&sampler_desc, &sampler_table, &err);
        CHECK(OK(r) && sampler_table, "wide descriptor sampler table: %d %s", r.code, err.why);
    }
    if (image_table && sampler_table) {
        nvn_gpu_cmd cmd = begin_cmd();
        const uint8_t pixel[4] = {8, 0, 0, 255};
        nvn_gpu_tex_upload(cmd, texture, 0, 0, NULL, pixel, sizeof pixel, sizeof pixel);
        nvn_gpu_set_pipe(cmd, pipe);
        for (uint32_t i = 0; i < POOL_IMAGES; i++) {
            r = nvn_gpu_pool_bind(cmd, NVN_GPU_SH_CS, i, image_table, &err);
            CHECK(OK(r), "wide descriptor image bind %u: %d %s", i, r.code, err.why);
        }
        r = nvn_gpu_pool_bind(cmd, NVN_GPU_SH_CS, POOL_IMAGES, sampler_table, &err);
        CHECK(OK(r), "wide descriptor sampler bind: %d %s", r.code, err.why);
        const nvn_gpu_binding binding = {.ent = POOL_IMAGES + 1, .cls = NVN_GPU_RES_SSBO,
            .u.b = {output, 0, sizeof zero}};
        nvn_gpu_bind(cmd, NVN_GPU_SH_CS, &binding, 1);
        nvn_gpu_dispatch(cmd, pipe, 1, 1, 1, NULL, 0);
        r = nvn_gpu_cmd_commit(cmd, 2, on_done, NULL, &err);
        CHECK(OK(r), "wide descriptor compute commit: %d %s", r.code, err.why);
        if (OK(r)) {
            r = nvn_gpu_fence_wait(2, 5000000000ull, &err);
            CHECK(OK(r), "wide descriptor compute wait: %d %s", r.code, err.why);
            const uint32_t got = *(const uint32_t *)buf_cpu(output);
            CHECK(got == 312, "wide descriptor compute: expected 39 × 8 = 312, got %u", got);
            printf("wide descriptor compute: 41 bindings, result=%u\n", got);
        }
    }
    if (sampler_table) nvn_gpu_pool_release(sampler_table);
    if (image_table) nvn_gpu_pool_release(image_table);
    if (sampler) nvn_gpu_samp_release(sampler);
    if (output) nvn_gpu_buf_release(output, NULL, NULL);
    if (view) nvn_gpu_view_release(view);
    if (texture) nvn_gpu_tex_release(texture);
    nvn_gpu_shader_release(shader);
}

int main(int argc, char **argv) {
    if (argc != 2) return 2;
    const char *memo = getenv("S2A_TEST_DESC_MEMO");
    g_memo_on = !memo || strcmp(memo, "0") != 0;
    char why[256] = {0};
    if (s2a_vk_device_create(&g_dev, why, sizeof why)) {
        fprintf(stderr, "wide descriptor device unavailable: %s\n", why);
        return 2;
    }
    printf("device: %s\n", g_dev.properties.deviceName);
    g_desc.host_device = &g_dev;
    if (!open_backend()) { s2a_vk_device_destroy(&g_dev, 0); return 2; }
    wide_graphics(argv[1]);
    wide_compute(argv[1]);
    nvn_gpu_err err = {0};
    CHECK(OK(nvn_gpu_close(5000000000ull, &err)), "wide descriptor close: %s", err.why);
    s2a_vk_device_destroy(&g_dev, 0);
    printf("wide descriptor graphics + compute failures=%d\n", g_fail);
    return g_fail ? 1 : 0;
}
