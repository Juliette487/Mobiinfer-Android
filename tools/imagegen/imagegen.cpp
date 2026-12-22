#include "imagegen.h"
#include "stable-diffusion.h"
#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <string>
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

struct imagegen_ctx { sd_ctx_t* sd = nullptr; };
namespace {
imagegen_trace_cb trace_cb = nullptr;
void* trace_data = nullptr;
thread_local const imagegen_gen_params* active = nullptr;
thread_local imagegen_ctx* owner = nullptr;
thread_local const imagegen_params* loading = nullptr;
thread_local int stage = IMAGEGEN_STAGE_ENCODING;
std::string last_error;
void trace(const char* fmt, ...) {
    if (!trace_cb) return;
    char line[768]; va_list ap; va_start(ap, fmt);
    vsnprintf(line, sizeof(line), fmt, ap); va_end(ap);
    for (char* p = line; *p; ++p) if (*p == '\n' || *p == '\r') *p = ' ';
    trace_cb(line, trace_data);
}
void memory_snapshot(const char* phase) {
    long long available = -1, rss = -1, peak = -1;
    char line[256];
    if (FILE* f = fopen("/proc/meminfo", "r")) {
        while (fgets(line, sizeof(line), f)) {
            if (sscanf(line, "MemAvailable: %lld kB", &available) == 1) break;
        }
        fclose(f);
    }
    if (FILE* f = fopen("/proc/self/status", "r")) {
        while (fgets(line, sizeof(line), f)) {
            long long value;
            if (sscanf(line, "VmRSS: %lld kB", &value) == 1) rss = value;
            if (sscanf(line, "VmHWM: %lld kB", &value) == 1) peak = value;
        }
        fclose(f);
    }
    trace("HAPPY_MEMORY phase=%s available_kb=%lld rss_kb=%lld peak_rss_kb=%lld", phase, available, rss, peak);
}
void log_cb(sd_log_level_t level, const char* text, void*) {
    if (!text) return;
    if (active && strstr(text, "generating image:")) memory_snapshot("sampling_begin");
    if (active && strstr(text, "decoding ")) memory_snapshot("decode_begin");
    if (active && (strstr(text, "decoding ") || strstr(text, "sampling completed"))) stage = IMAGEGEN_STAGE_DECODING;
    // Never persist user prompt/token text in diagnostics.
    if (strstr(text, "prompt") || strstr(text, "parse '") || strstr(text, "tokens [")) return;
    trace("[happy:%d] %s", (int)level, text);
}
void progress(int step, int total, float seconds, void*) {
    if (loading && loading->on_load_step) loading->on_load_step(0, IMAGEGEN_STAGE_LOADING, step, total, seconds * 1000., loading->on_load_step_user_data);
    if (active && active->on_step && !active->on_step(1, stage, step, total, seconds * 1000., active->on_step_user_data) && owner)
        sd_cancel_generation(owner->sd, SD_CANCEL_ALL);
}
void preview(int step, int count, sd_image_t* images, bool, void*) {
    stage = IMAGEGEN_STAGE_SAMPLING;
    if (!active || !active->on_preview || count < 1 || !images || !images[0].data) return;
    const auto& im = images[0];
    if (im.channel != 3) return;
    active->on_preview(1, step, im.width, im.height, im.data, active->on_preview_user_data);
}
struct ActiveGuard {
    ~ActiveGuard() { active = nullptr; owner = nullptr; }
};
}
extern "C" {
void imagegen_set_trace_callback(imagegen_trace_cb cb, void* data) { trace_cb = cb; trace_data = data; }
imagegen_ctx* imagegen_init(const imagegen_params* p) {
    if (!p || !p->diffusion_model_path) return nullptr;
    sd_set_log_callback(log_cb, nullptr);
    sd_set_progress_callback(progress, nullptr);
    sd_set_preview_callback(preview, PREVIEW_PROJ, 1, true, false, nullptr);
    sd_ctx_params_t s; sd_ctx_params_init(&s);
    s.diffusion_model_path = p->diffusion_model_path;
    s.llm_path = p->llm_path; s.vae_path = p->vae_path;
    s.backend = p->backend; s.n_threads = 4;
    s.enable_mmap = p->enable_mmap;
    s.flash_attn = true; s.diffusion_flash_attn = true; s.vae_conv_direct = true;
    // Upstream's documented low-memory option: release TE weight residency
    // after encoding while keeping TE execution on HTP.
    s.params_backend = "te=disk";
    trace("HAPPY_ENGINE sdcpp=1204a2d4cdebe9aae012d1e06a61e5e0a978e1c1 ggml=f0ac7d87039573d032db5382e3d211127eac7ea2 backend=%s threads=4 fa=on vae_conv_direct=on params=te=disk", s.backend ? s.backend : "auto");
    loading = p;
    sd_ctx_t* sd = nullptr;
    try { sd = new_sd_ctx(&s); } catch (...) { loading = nullptr; throw; }
    loading = nullptr;
    if (!sd) return nullptr;
    auto* result = new imagegen_ctx; result->sd = sd; return result;
}
void imagegen_free(imagegen_ctx* c) { if (c) { free_sd_ctx(c->sd); delete c; } }
const char* imagegen_model_version(const imagegen_ctx* c) { return c ? sd_get_model_version_name(c->sd) : "Unknown"; }
bool imagegen_generate(imagegen_ctx* c, const imagegen_gen_params* p, const char* path,
                       imagegen_progress_cb cb, void* data, const char** err, int64_t* seed_out) {
    if (err) *err = nullptr;
    if (seed_out) *seed_out = -1;
    if (!c || !p || !path) { if (err) *err = "invalid arguments"; return false; }
    if (cb && !cb(0, p->steps, data)) { if (err) *err = "cancelled"; return false; }
    sd_img_gen_params_t g; sd_img_gen_params_init(&g);
    g.prompt = p->prompt; g.negative_prompt = p->negative_prompt;
    g.width = p->width; g.height = p->height;
    g.sample_params.sample_steps = p->steps;
    g.sample_params.guidance.txt_cfg = p->cfg_scale;
    g.sample_params.sample_method = EULER_SAMPLE_METHOD;
    g.seed = p->seed < 0 ? (std::random_device{}() & 0x7fffffff) : (p->seed & 0xffffffffLL);
    // Honor the host's memory-aware tiling decision instead of forcing off.
    g.vae_tiling_params.enabled = p->vae_tiling;
    trace("HAPPY_MEMORY vae_tiling=%d width=%d height=%d", p->vae_tiling, g.width, g.height);
    active = p; owner = c; stage = IMAGEGEN_STAGE_ENCODING; ActiveGuard guard;
    sd_image_t* images = nullptr; int count = 0;
    memory_snapshot("generation_begin");
    bool generated = generate_image(c->sd, &g, &images, &count);
    memory_snapshot("generation_return");
    struct ImagesGuard { sd_image_t* images; int count; ~ImagesGuard() { free_sd_images(images, count); } } cleanup{images, count};
    if (!generated || !images || count < 1 || !images[0].data) {
        if (err) *err = "happy generate_image failed (see native log)";
        return false;
    }
    auto& im = images[0];
    bool ok = stbi_write_png(path, im.width, im.height, im.channel, im.data, im.width * im.channel) != 0;
    if (!ok && err) *err = "failed to write PNG";
    if (ok && seed_out) *seed_out = g.seed;
    trace("HAPPY_ENGINE generation_finished ok=%d width=%u height=%u", ok, im.width, im.height);
    return ok;
}
}
