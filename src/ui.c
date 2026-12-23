/* Software renderer on top of sceVideoOut, two buffers. */
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <orbis/libkernel.h>
#include <orbis/VideoOut.h>
#include <orbis/SystemService.h>
#include "ui.h"
#include "pad.h"
#include "font8x8.h"
#include "log.h"

int sceSysUtilSendSystemNotificationWithText(int type, const char *msg);

#define FB_COUNT 2
#define ALIGN_2M 0x200000UL

static int video = -1;
static OrbisKernelEqueue flip_queue;
static off_t dmem_off;
static size_t dmem_size;
static uint32_t *fb[FB_COUNT];
static int back;
static int64_t frame_id;
static char toast_text[160];
static int toast_ok;
static uint64_t toast_until;

int ui_init(void)
{
    size_t one = ((size_t)UI_W * UI_H * 4 + ALIGN_2M - 1) & ~(ALIGN_2M - 1);
    void *mem = NULL;
    void *ptrs[FB_COUNT];
    OrbisVideoOutBufferAttribute attr;
    int i;

    video = sceVideoOutOpen(ORBIS_VIDEO_USER_MAIN, ORBIS_VIDEO_OUT_BUS_MAIN, 0, 0);
    if (video < 0) { log_msg("VideoOutOpen: 0x%08x", video); return -1; }
    if (sceKernelCreateEqueue(&flip_queue, "flip") < 0) return -1;
    if (sceVideoOutAddFlipEvent(flip_queue, video, NULL) < 0) return -1;

    dmem_size = one * FB_COUNT;
    if (sceKernelAllocateDirectMemory(0, sceKernelGetDirectMemorySize(), dmem_size,
                                      ALIGN_2M, 3, &dmem_off) < 0) return -1;
    if (sceKernelMapDirectMemory(&mem, dmem_size, 0x33, 0, dmem_off, ALIGN_2M) < 0) return -1;
    for (i = 0; i < FB_COUNT; i++) {
        fb[i] = (uint32_t *)((uint8_t *)mem + one * i);
        ptrs[i] = fb[i];
    }
    sceVideoOutSetBufferAttribute(&attr, 0x80000000, 1, 0, UI_W, UI_H, UI_W);
    if (sceVideoOutRegisterBuffers(video, 0, ptrs, FB_COUNT, &attr) < 0) return -1;
    sceVideoOutSetFlipRate(video, 0);
    sceSystemServiceHideSplashScreen();
    return 0;
}

void ui_shutdown(void)
{
    if (video >= 0) sceVideoOutClose(video);
    if (dmem_size) sceKernelReleaseDirectMemory(dmem_off, dmem_size);
    video = -1;
    dmem_size = 0;
}

void ui_fill(int x, int y, int w, int h, uint32_t color)
{
    int i, j;
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > UI_W) w = UI_W - x;
    if (y + h > UI_H) h = UI_H - y;
    for (j = 0; j < h; j++) {
        uint32_t *row = fb[back] + (size_t)(y + j) * UI_W + x;
        for (i = 0; i < w; i++) row[i] = color;
    }
}

void ui_clear(void) { ui_fill(0, 0, UI_W, UI_H, UI_BLACK); }

void ui_draw_text(int x, int y, uint32_t color, const char *str)
{
    int row, col, cx = x;
    for (; str && *str; str++) {
        unsigned char c = (unsigned char)*str;
        if (c == '\n') { cx = x; y += UI_CHAR + 4; continue; }
        if ((c & 0xC0) == 0x80) continue;      /* UTF-8 tail byte */
        if (c < 0x20 || c > 0x7E) c = '?';
        for (row = 0; row < 8; row++)
            for (col = 0; col < 8; col++)
                if (font8x8_basic[c - 0x20][row] & (1 << col))
                    ui_fill(cx + col * 2, y + row * 2, 2, 2, color);
        cx += UI_CHAR;
    }
}

void ui_draw_box(int x, int y, int w, int h, const char *title)
{
    int cols = w / UI_CHAR, rows = h / UI_CHAR, i;
    for (i = 0; i < cols; i++) {
        const char *s = (i == 0 || i == cols - 1) ? "+" : "-";
        ui_draw_text(x + i * UI_CHAR, y, UI_DIM, s);
        ui_draw_text(x + i * UI_CHAR, y + (rows - 1) * UI_CHAR, UI_DIM, s);
    }
    for (i = 1; i < rows - 1; i++) {
        ui_draw_text(x, y + i * UI_CHAR, UI_DIM, "|");
        ui_draw_text(x + (cols - 1) * UI_CHAR, y + i * UI_CHAR, UI_DIM, "|");
    }
    if (title && *title) {
        char buf[128];
        snprintf(buf, sizeof(buf), "[ %s ]", title);
        ui_fill(x + 2 * UI_CHAR, y, (int)strlen(buf) * UI_CHAR, UI_CHAR, UI_BLACK);
        ui_draw_text(x + 2 * UI_CHAR, y, UI_GREEN, buf);
    }
}

void ui_toast(int ok, const char *text)
{
    snprintf(toast_text, sizeof(toast_text), "%s %s", ok ? "[OK]" : "[ERR]", text);
    toast_ok = ok;
    toast_until = sceKernelGetProcessTime() + 4000000ULL;
    sceSysUtilSendSystemNotificationWithText(222, toast_text);
    log_msg("%s", toast_text);
}

void ui_flip(void)
{
    OrbisVideoOutFlipStatus st;
    OrbisKernelEvent ev;
    int n = 0, tries;

    if (sceKernelGetProcessTime() < toast_until)   /* on-screen fallback */
        ui_draw_text(40, UI_H - 40, toast_ok ? UI_GREEN : UI_RED, toast_text);

    if (sceVideoOutSubmitFlip(video, back, ORBIS_VIDEO_OUT_FLIP_VSYNC, ++frame_id) < 0) {
        sceKernelUsleep(16000);
        return;
    }
    for (tries = 0; tries < 5; tries++) {   /* bounded: never hang */
        uint32_t timeout = 100000;           /* microseconds */
        if (sceVideoOutGetFlipStatus(video, &st) < 0 || st.flipArg >= frame_id) break;
        if (sceKernelWaitEqueue(flip_queue, &ev, 1, &n, &timeout) < 0) break;
    }
    back = (back + 1) % FB_COUNT;
}

uint32_t ui_poll(void) { return pad_poll(); }

int ui_confirm(const char *question)
{
    for (;;) {
        uint32_t p = ui_poll();
        if (p & ORBIS_PAD_BUTTON_CROSS) return 1;
        if (p & ORBIS_PAD_BUTTON_CIRCLE) return 0;
        ui_clear();
        ui_draw_box(320, 432, 1280, 192, "CONFIRM");
        ui_draw_text(368, 496, UI_YELLOW, question);
        ui_draw_text(368, 560, UI_GREEN, "CROSS: YES    CIRCLE: NO");
        ui_flip();
    }
}

void ui_busy(const char *text)
{
    ui_clear();
    ui_draw_text(48, 512, UI_YELLOW, text);
    ui_flip();
}

int ui_move(int sel, int count, uint32_t p)
{
    if (p & ORBIS_PAD_BUTTON_UP) sel--;
    if (p & ORBIS_PAD_BUTTON_DOWN) sel++;
    if (sel >= count) sel = count - 1;
    return sel < 0 ? 0 : sel;
}

void ui_list(int y, int count, int sel,
             void (*row)(int i, char *buf, size_t n, uint32_t *color))
{
    int rows = (950 - y) / 28, first = sel >= rows ? sel - rows + 1 : 0, i;
    char buf[160];
    for (i = first; i < count && i < first + rows; i++, y += 28) {
        uint32_t color = UI_GREEN;
        row(i, buf, sizeof(buf), &color);
        if (i == sel) ui_draw_text(48, y, UI_YELLOW, ">");
        ui_draw_text(80, y, color, buf);
    }
}
