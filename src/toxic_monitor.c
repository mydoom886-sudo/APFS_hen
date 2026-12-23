#include <stdio.h>
#include <orbis/libkernel.h>
#include "toxic_monitor.h"
#include "pad.h"
#include "fs_utils.h"
#include "sysinfo.h"

#define PAYLOAD "/data/payloads/linux-2048mb.bin"

static int cpu, soc, ftp, payload;
static char free_data[24], free_user[24];

/* a raw .bin is not an SPRX module, so the fallback toast is the usual result */
int apfs_launch_payload(const char *path)
{
    if (!fs_exists(path)) { ui_toast(0, "Payload missing"); return -1; }
    if (sceKernelLoadStartModule(path, 0, NULL, 0, NULL, NULL) < 0) {
        ui_toast(0, "Payload found, use Payloader LaunchPad");
        return -1;
    }
    ui_toast(1, "Module started");
    return 0;
}

static void space(const char *path, char *out, size_t n)
{
    uint64_t b;
    if (fs_free_bytes(path, &b) == 0) fs_format_size(b, out, n);
    else snprintf(out, n, "N/A");
}

static void refresh(void)
{
    cpu = sys_cpu_temp();
    soc = sys_soc_temp();
    ftp = sys_ftp_ok();
    payload = fs_exists(PAYLOAD);
    space("/data", free_data, sizeof(free_data));
    space("/user/data", free_user, sizeof(free_user));
}

static int input(uint32_t p)
{
    if (p & ORBIS_PAD_BUTTON_CROSS) refresh();
    else if (p & ORBIS_PAD_BUTTON_TRIANGLE) apfs_launch_payload(PAYLOAD);
    else return 0;
    return 1;
}

static void line(int y, uint32_t color, const char *label, const char *value)
{
    char s[128];
    snprintf(s, sizeof(s), "%-20s %s", label, value);
    ui_draw_text(48, y, color, s);
}

static void temp(int y, const char *label, int t, int hot)
{
    char v[24] = "N/A";
    if (t >= 0) snprintf(v, sizeof(v), "%d C%s", t, hot ? "  HOT!" : "");
    line(y, hot ? UI_RED : UI_GREEN, label, v);
}

static void draw(void)
{
    temp(144, "CPU TEMP", cpu, 0);
    temp(184, "SOC TEMP", soc, soc > 80);
    line(224, UI_GREEN, "FREE /data", free_data);
    line(264, UI_GREEN, "FREE /user/data", free_user);
    line(304, ftp ? UI_GREEN : UI_RED, "FTP 2121", ftp ? "OK" : "OFF");
    line(344, payload ? UI_GREEN : UI_RED, "KALI PAYLOAD", payload ? "EXISTS" : "MISSING");
    ui_draw_text(48, 408, UI_DIM, "TRIANGLE: LAUNCH KALI PAYLOAD");
}

const module_t toxic_monitor = { .refresh = refresh, .input = input, .draw = draw,
                                 .help = "CROSS: REFRESH" };
