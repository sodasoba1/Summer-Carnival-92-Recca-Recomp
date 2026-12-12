/*
 * cyc_deko3d.c — deko3d video path for the Switch build (see cyc_deko3d.h).
 *
 * What moves to the GPU: everything about showing the picture. The engine's
 * ARGB8888 frame is copied into a pitch-linear texture, then one quad is
 * drawn, scaled, filtered and letterboxed, onto a swapchain image. Before
 * this, SDL's software renderer did the same upscale on the CPU every frame.
 *
 * What does not move: the picture itself. the engine still renders its
 * 256x240 (+ widescreen margins) frame on the CPU, so the emulated console
 * behaves exactly as it did. GPU tile rendering is a separate, larger step.
 *
 * Every step checks its result. A failure returns 0 from cyc_deko3d_init()
 * and the caller keeps the SDL video path, so a missing deko3d runtime
 * cannot leave the game with no display.
 */
#include "cyc_deko3d.h"

#if defined(__SWITCH__)

#include <switch.h>
#include <deko3d.h>

#include <stdio.h>
#include <string.h>

/* Compiled by uam at build time and turned into byte arrays by
 * tools/cyc/dksh_to_header.py. */
#include "cyc_deko3d_shaders.h"

#define FB_COUNT       2                       /* swapchain images */
#define CMD_MEM_SIZE   (64 * 1024)             /* command recording memory */
#define CODE_MEM_SIZE  (16 * 1024)             /* two shader modules */
#define SETUP_BLOCK    256                     /* uniform block + descriptors */
#define UBO_OFF        0                       /* 256-byte aligned */
#define IMG_DESC_OFF   0                       /* image descriptor set */
#define SMP_DESC_OFF   64                      /* sampler descriptor set */
#define PIC_PITCH_ALIGN 32                     /* deko3d pitch-linear alignment */

static struct {
    int        active;
    int        width, height;      /* the picture, in pixels */
    int        stride;             /* picture row pitch in bytes */
    int        screen_w, screen_h;
    int        linear;             /* sample with linear filtering */
    int        integer;            /* integer scaling when it fits */
    int        vsync;              /* block on the display refresh */
    int        fence_armed;
    int        mode_check;         /* frames since the docked/handheld check */
    DkDevice   device;
    DkQueue    queue;
    DkSwapchain swapchain;
    DkMemBlock framebuffer_mem;
    DkImage    framebuffer[FB_COUNT];
    DkImageView framebuffer_view[FB_COUNT];
    DkMemBlock code_mem;
    DkShader   vsh, fsh;
    DkMemBlock cmd_mem;
    DkCmdBuf   cmd;
    DkMemBlock picture_mem;
    DkImage    picture;
    DkImageView picture_view;
    DkMemBlock setup_mem;          /* the quad rectangle (uniform block) */
    DkMemBlock desc_mem;           /* image + sampler descriptors */
    DkFence    fence;
} g;

static void log_fail(const char *what)
{
    fprintf(stderr, "deko3d: %s failed; using SDL video\n", what);
    fflush(stderr);
}

/* ---- shaders ---- */

static int shader_load(DkShader *shader, const unsigned char *code, unsigned size, uint32_t offset)
{
    memcpy((uint8_t *)dkMemBlockGetCpuAddr(g.code_mem) + offset, code, size);
    DkShaderMaker maker;
    dkShaderMakerDefaults(&maker, g.code_mem, offset);
    dkShaderInitialize(shader, &maker);
    return dkShaderIsValid(shader);
}

/* ---- the picture texture ---- */

static int picture_create(int width, int height)
{
    /* A pitch-linear image can be written straight from the CPU: no staging
     * buffer and no copy command. deko3d generates the texture descriptor
     * (TIC) for pitch-linear images, so sampling works the same way. */
    int stride = (width * 4 + PIC_PITCH_ALIGN - 1) & ~(PIC_PITCH_ALIGN - 1);
    uint32_t size = (uint32_t)((uint64_t)stride * (uint64_t)height);
    size = (size + DK_MEMBLOCK_ALIGNMENT - 1) & ~(DK_MEMBLOCK_ALIGNMENT - 1);

    if (g.picture_mem) {
        dkMemBlockDestroy(g.picture_mem);
        g.picture_mem = NULL;
    }

    DkImageLayoutMaker layout_maker;
    dkImageLayoutMakerDefaults(&layout_maker, g.device);
    layout_maker.type = DkImageType_2D;
    layout_maker.flags = DkImageFlags_PitchLinear;
    layout_maker.format = DkImageFormat_RGBA8_Unorm;
    layout_maker.dimensions[0] = (uint32_t)width;
    layout_maker.dimensions[1] = (uint32_t)height;
    layout_maker.pitchStride = (uint32_t)stride;

    DkImageLayout layout;
    dkImageLayoutInitialize(&layout, &layout_maker);
    if (dkImageLayoutGetSize(&layout) > size)
        size = (uint32_t)((dkImageLayoutGetSize(&layout) + DK_MEMBLOCK_ALIGNMENT - 1) & ~(DK_MEMBLOCK_ALIGNMENT - 1));

    DkMemBlockMaker block_maker;
    dkMemBlockMakerDefaults(&block_maker, g.device, size);
    block_maker.flags = DkMemBlockFlags_CpuCached | DkMemBlockFlags_GpuCached | DkMemBlockFlags_Image;
    g.picture_mem = dkMemBlockCreate(&block_maker);
    if (!g.picture_mem) {
        log_fail("picture memory");
        return 0;
    }

    dkImageInitialize(&g.picture, &layout, g.picture_mem, 0);
    dkImageViewDefaults(&g.picture_view, &g.picture);

    /* The image descriptor lives in GPU visible memory and is bound as a
     * descriptor set; the sampling state is set in the fragment shader. */
    dkImageDescriptorInitialize((DkImageDescriptor *)((uint8_t *)dkMemBlockGetCpuAddr(g.desc_mem) + IMG_DESC_OFF),
                                &g.picture_view, false, false);

    g.width = width;
    g.height = height;
    g.stride = stride;
    return 1;
}

static void sampler_update(void)
{
    DkSampler sampler;
    dkSamplerDefaults(&sampler);
    sampler.minFilter = g.linear ? DkFilter_Linear : DkFilter_Nearest;
    sampler.magFilter = g.linear ? DkFilter_Linear : DkFilter_Nearest;
    sampler.wrapMode[0] = DkWrapMode_ClampToEdge;
    sampler.wrapMode[1] = DkWrapMode_ClampToEdge;
    sampler.wrapMode[2] = DkWrapMode_ClampToEdge;
    dkSamplerDescriptorInitialize((DkSamplerDescriptor *)((uint8_t *)dkMemBlockGetCpuAddr(g.desc_mem) + SMP_DESC_OFF),
                                  &sampler);
}

/* ---- setup ---- */

static int screen_size_query(int *width, int *height)
{
    /* deko3d scales whatever the window holds to the display, so a 720p
     * window is sharp in handheld mode and upscaled when docked. */
    if (appletGetOperationMode() == AppletOperationMode_Console) {
        *width = 1920;
        *height = 1080;
    } else {
        *width = 1280;
        *height = 720;
    }
    return 1;
}

/* Release the swapchain and its images. Waits for the GPU first: nothing may
 * still be reading them. */
static void framebuffers_release(void)
{
    if (g.queue) dkQueueWaitIdle(g.queue);
    if (g.swapchain) {
        dkSwapchainDestroy(g.swapchain);
        g.swapchain = NULL;
    }
    if (g.framebuffer_mem) {
        dkMemBlockDestroy(g.framebuffer_mem);
        g.framebuffer_mem = NULL;
    }
    memset(g.framebuffer, 0, sizeof(g.framebuffer));
    memset(g.framebuffer_view, 0, sizeof(g.framebuffer_view));
}

static int framebuffers_create(void)
{    DkImageLayoutMaker layout_maker;
    dkImageLayoutMakerDefaults(&layout_maker, g.device);
    layout_maker.type = DkImageType_2D;
    layout_maker.flags = DkImageFlags_UsageRender | DkImageFlags_UsagePresent;
    layout_maker.format = DkImageFormat_RGBA8_Unorm;
    layout_maker.dimensions[0] = (uint32_t)g.screen_w;
    layout_maker.dimensions[1] = (uint32_t)g.screen_h;

    DkImageLayout layout;
    dkImageLayoutInitialize(&layout, &layout_maker);
    uint32_t size = dkImageLayoutGetSize(&layout);
    uint32_t align = dkImageLayoutGetAlignment(&layout);
    size = (size + align - 1) & ~(align - 1);

    DkMemBlockMaker block_maker;
    dkMemBlockMakerDefaults(&block_maker, g.device, size * FB_COUNT);
    block_maker.flags = DkMemBlockFlags_GpuCached | DkMemBlockFlags_Image;
    g.framebuffer_mem = dkMemBlockCreate(&block_maker);
    if (!g.framebuffer_mem) {
        log_fail("framebuffer memory");
        return 0;
    }

    DkImage const *images[FB_COUNT];
    for (int i = 0; i < FB_COUNT; ++i) {
        dkImageInitialize(&g.framebuffer[i], &layout, g.framebuffer_mem, (uint32_t)i * size);
        dkImageViewDefaults(&g.framebuffer_view[i], &g.framebuffer[i]);
        images[i] = &g.framebuffer[i];
    }

    DkSwapchainMaker swapchain_maker;
    dkSwapchainMakerDefaults(&swapchain_maker, g.device, nwindowGetDefault(), images, FB_COUNT);
    g.swapchain = dkSwapchainCreate(&swapchain_maker);
    if (!g.swapchain) {
        log_fail("swapchain");
        return 0;
    }
    dkSwapchainSetSwapInterval(g.swapchain, g.vsync ? 1 : 0);
    return 1;
}

int cyc_deko3d_init(int picture_width, int picture_height)
{
    memset(&g, 0, sizeof(g));
    g.linear = 1;
    g.vsync = 1;

    if (picture_width <= 0 || picture_height <= 0) return 0;
    screen_size_query(&g.screen_w, &g.screen_h);

    DkDeviceMaker device_maker;
    dkDeviceMakerDefaults(&device_maker);
    g.device = dkDeviceCreate(&device_maker);
    if (!g.device) {
        log_fail("device");
        return 0;
    }
    if (!framebuffers_create()) goto fail;

    /* Shader code memory, then the two modules. */
    DkMemBlockMaker block_maker;
    dkMemBlockMakerDefaults(&block_maker, g.device, CODE_MEM_SIZE);
    block_maker.flags = DkMemBlockFlags_CpuUncached | DkMemBlockFlags_GpuCached | DkMemBlockFlags_Code;
    g.code_mem = dkMemBlockCreate(&block_maker);
    if (!g.code_mem) {
        log_fail("shader memory");
        goto fail;
    }
    {
        uint32_t offset = 0;
        if (!shader_load(&g.vsh, cyc_deko3d_vsh_dksh, (unsigned)sizeof(cyc_deko3d_vsh_dksh), offset)) {
            log_fail("vertex shader");
            goto fail;
        }
        offset = (uint32_t)((sizeof(cyc_deko3d_vsh_dksh) + DK_SHADER_CODE_ALIGNMENT - 1) & ~(DK_SHADER_CODE_ALIGNMENT - 1));
        if (!shader_load(&g.fsh, cyc_deko3d_fsh_dksh, (unsigned)sizeof(cyc_deko3d_fsh_dksh), offset)) {
            log_fail("fragment shader");
            goto fail;
        }
    }

    /* Command buffer and queue. */
    dkMemBlockMakerDefaults(&block_maker, g.device, CMD_MEM_SIZE);
    block_maker.flags = DkMemBlockFlags_CpuUncached | DkMemBlockFlags_GpuCached;
    g.cmd_mem = dkMemBlockCreate(&block_maker);
    if (!g.cmd_mem) {
        log_fail("command memory");
        goto fail;
    }
    DkCmdBufMaker cmdbuf_maker;
    dkCmdBufMakerDefaults(&cmdbuf_maker, g.device);
    g.cmd = dkCmdBufCreate(&cmdbuf_maker);
    if (!g.cmd) {
        log_fail("command buffer");
        goto fail;
    }
    dkCmdBufAddMemory(g.cmd, g.cmd_mem, 0, CMD_MEM_SIZE);

    DkQueueMaker queue_maker;
    dkQueueMakerDefaults(&queue_maker, g.device);
    queue_maker.flags = DkQueueFlags_Graphics;
    g.queue = dkQueueCreate(&queue_maker);
    if (!g.queue) {
        log_fail("queue");
        goto fail;
    }

    /* The quad rectangle and the descriptors. */
    dkMemBlockMakerDefaults(&block_maker, g.device, SETUP_BLOCK);
    block_maker.flags = DkMemBlockFlags_CpuUncached | DkMemBlockFlags_GpuCached;
    g.setup_mem = dkMemBlockCreate(&block_maker);
    g.desc_mem = dkMemBlockCreate(&block_maker);
    if (!g.setup_mem || !g.desc_mem) {
        log_fail("descriptor memory");
        goto fail;
    }
    sampler_update();
    if (!picture_create(picture_width, picture_height)) goto fail;

    g.active = 1;
    {
        const char *mode = g.screen_w > 1280 ? "docked" : "handheld";
        fprintf(stderr, "deko3d: %dx%d picture on a %dx%d %s screen\n", g.width, g.height, g.screen_w, g.screen_h, mode);
        fflush(stderr);
    }
    return 1;

fail:
    cyc_deko3d_shutdown();
    return 0;
}

void cyc_deko3d_shutdown(void)
{
    if (g.queue) dkQueueWaitIdle(g.queue);
#define DESTROY(handle, fn) do { if (handle) { fn(handle); handle = NULL; } } while (0)
    DESTROY(g.swapchain, dkSwapchainDestroy);
    DESTROY(g.queue, dkQueueDestroy);
    DESTROY(g.cmd, dkCmdBufDestroy);
    DESTROY(g.cmd_mem, dkMemBlockDestroy);
    DESTROY(g.picture_mem, dkMemBlockDestroy);
    DESTROY(g.code_mem, dkMemBlockDestroy);
    DESTROY(g.framebuffer_mem, dkMemBlockDestroy);
    DESTROY(g.setup_mem, dkMemBlockDestroy);
    DESTROY(g.desc_mem, dkMemBlockDestroy);
    DESTROY(g.device, dkDeviceDestroy);
#undef DESTROY
    memset(&g, 0, sizeof(g));
}

int cyc_deko3d_active(void) { return g.active; }

void cyc_deko3d_screen_size(int *width, int *height)
{
    if (width) *width = g.screen_w;
    if (height) *height = g.screen_h;
}

void cyc_deko3d_set_linear_filter(int linear)
{
    if (g.linear == (linear != 0)) return;
    g.linear = linear != 0;
    if (g.desc_mem) sampler_update();
}

void cyc_deko3d_set_integer_scale(int integer) { g.integer = integer != 0; }

void cyc_deko3d_set_vsync(int vsync)
{
    g.vsync = vsync != 0;
    if (g.swapchain) dkSwapchainSetSwapInterval(g.swapchain, g.vsync ? 1 : 0);
}

int cyc_deko3d_vsync(void) { return g.vsync; }

/* The picture's rectangle on screen, letterboxed, in normalized device
 * coordinates: x0, y0 (top), x1, y1 (bottom). */
static void quad_rect(float out[4])
{
    float scale = (float)g.screen_w / (float)g.width;
    float fit = (float)g.screen_h / (float)g.height;
    if (fit < scale) scale = fit;
    if (g.integer && scale >= 1.0f) scale = (float)(int)scale;

    float w = (float)g.width * scale;
    float h = (float)g.height * scale;
    float x = ((float)g.screen_w - w) * 0.5f;
    float y = ((float)g.screen_h - h) * 0.5f;

    out[0] = x / (float)g.screen_w * 2.0f - 1.0f;
    out[1] = 1.0f - y / (float)g.screen_h * 2.0f;
    out[2] = (x + w) / (float)g.screen_w * 2.0f - 1.0f;
    out[3] = 1.0f - (y + h) / (float)g.screen_h * 2.0f;
}

void cyc_deko3d_present(const uint32_t *argb, int width, int height)
{
    if (!g.active || !argb || width <= 0 || height <= 0) return;

    /* Wait for the previous frame: it reads the picture memory and the
     * quad rectangle, and its command list lives in the command buffer. */
    if (g.fence_armed) {
        dkFenceWait(&g.fence, -1);
        g.fence_armed = 0;
    }

    /* Follow the console between handheld and docked: the window size is
     * fixed at creation, so a mode change needs new images. Checked about
     * once a second, not every frame (it is a service call). */
    if (++g.mode_check >= 64) {
        int mode_w = 0, mode_h = 0;
        g.mode_check = 0;
        screen_size_query(&mode_w, &mode_h);
        if (mode_w != g.screen_w || mode_h != g.screen_h) {
            if (g.fence_armed) {
                dkFenceWait(&g.fence, -1);
                g.fence_armed = 0;
            }
            framebuffers_release();
            g.screen_w = mode_w;
            g.screen_h = mode_h;
            if (!framebuffers_create()) {
                log_fail("swapchain (mode change)");
                g.active = 0;
                return;
            }
        }
    }

    if (width != g.width || height != g.height) {
        if (!picture_create(width, height)) return;
    }

    /* Copy the picture into its texture, row by row, and make it visible. */
    uint8_t *dst = (uint8_t *)dkMemBlockGetCpuAddr(g.picture_mem);
    size_t row = (size_t)width * 4;
    if (row == (size_t)g.stride) {
        memcpy(dst, argb, row * (size_t)height);
    } else {
        for (int y = 0; y < height; ++y)
            memcpy(dst + (size_t)y * (size_t)g.stride, (const uint8_t *)argb + (size_t)y * row, row);
    }
    dkMemBlockFlushCpuCache(g.picture_mem, 0, (uint32_t)((size_t)g.stride * (size_t)height));

    quad_rect((float *)dkMemBlockGetCpuAddr(g.setup_mem));

    int slot = dkQueueAcquireImage(g.queue, g.swapchain);
    if (slot < 0 || slot >= FB_COUNT) return;

    dkCmdBufClear(g.cmd);
    dkCmdBufAddMemory(g.cmd, g.cmd_mem, 0, CMD_MEM_SIZE);

    dkCmdBufBindRenderTarget(g.cmd, &g.framebuffer_view[slot], NULL);
    DkViewport viewport = { 0.0f, 0.0f, (float)g.screen_w, (float)g.screen_h, 0.0f, 1.0f };
    DkScissor scissor = { 0, 0, (uint32_t)g.screen_w, (uint32_t)g.screen_h };
    dkCmdBufSetViewports(g.cmd, 0, &viewport, 1);
    dkCmdBufSetScissors(g.cmd, 0, &scissor, 1);
    /* The bars around the picture. */
    dkCmdBufClearColorFloat(g.cmd, 0, DkColorMask_RGBA, 0.0f, 0.0f, 0.0f, 1.0f);

    DkShader const *shaders[2] = { &g.vsh, &g.fsh };
    dkCmdBufBindShaders(g.cmd, DkStageFlag_GraphicsMask, shaders, 2);

    DkRasterizerState rasterizer;
    DkColorState color;
    DkColorWriteState write;
    dkRasterizerStateDefaults(&rasterizer);
    rasterizer.cullMode = DkFace_None;
    dkColorStateDefaults(&color);
    dkColorWriteStateDefaults(&write);
    dkCmdBufBindRasterizerState(g.cmd, &rasterizer);
    dkCmdBufBindColorState(g.cmd, &color);
    dkCmdBufBindColorWriteState(g.cmd, &write);

    dkCmdBufBindUniformBuffer(g.cmd, DkStage_Vertex, 0, dkMemBlockGetGpuAddr(g.setup_mem) + UBO_OFF, 16);
    dkCmdBufBindImageDescriptorSet(g.cmd, dkMemBlockGetGpuAddr(g.desc_mem) + IMG_DESC_OFF, 1);
    dkCmdBufBindSamplerDescriptorSet(g.cmd, dkMemBlockGetGpuAddr(g.desc_mem) + SMP_DESC_OFF, 1);
    dkCmdBufBindTexture(g.cmd, DkStage_Fragment, 0, dkMakeTextureHandle(0, 0));

    dkCmdBufDraw(g.cmd, DkPrimitive_Triangles, 6, 1, 0, 0);

    dkQueueSubmitCommands(g.queue, dkCmdBufFinishList(g.cmd));
    dkQueueSignalFence(g.queue, &g.fence, true);
    g.fence_armed = 1;
    dkQueuePresentImage(g.queue, g.swapchain, slot);
}

#else

/* Not a Switch build: the module is inert so the header still links. */
int  cyc_deko3d_init(int picture_width, int picture_height) { (void)picture_width; (void)picture_height; return 0; }
void cyc_deko3d_shutdown(void) {}
int  cyc_deko3d_active(void) { return 0; }
void cyc_deko3d_screen_size(int *width, int *height) { if (width) *width = 0; if (height) *height = 0; }
void cyc_deko3d_present(const uint32_t *argb, int width, int height) { (void)argb; (void)width; (void)height; }
void cyc_deko3d_set_linear_filter(int linear) { (void)linear; }
void cyc_deko3d_set_integer_scale(int integer) { (void)integer; }
void cyc_deko3d_set_vsync(int vsync) { (void)vsync; }
int  cyc_deko3d_vsync(void) { return 0; }

#endif
