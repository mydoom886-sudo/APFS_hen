#include <stdio.h>
#include <orbis/libkernel.h>
#include <orbis/SystemService.h>
#include "ui.h"
#include "pad.h"
#include "log.h"
#include "fs_utils.h"
#include "sysinfo.h"
#ifdef USE_LIBJBC
#include "jailbreak.h"
#endif

/* weak: the project links before the module files are added */
extern const module_t cheat_medic    __attribute__((weak));
extern const module_t torrent_reaper __attribute__((weak));
extern const module_t toxic_monitor  __attribute__((weak));
extern const module_t save_grave     __attribute__((weak));

#define TABS 4
static const char *names[TABS] = {
    "CHEAT MEDIC", "TORRENT REAPER", "TOXIC MONITOR", "SAVE GRAVE" };

static void unsandbox(void)
{
#ifdef USE_LIBJBC
    struct jbc_cred cred;
    jbc_get_cred(&cred);
    jbc_jailbreak_cred(&cred);
    jbc_set_cred(&cred);
#endif
}

static void status_line(char *out, size_t n)
{
    char temp[16] = "N/A", space[24] = "N/A";
    uint64_t bytes;
    int t = sys_soc_temp();

    if (t >= 0) snprintf(temp, sizeof(temp), "%d C%s", t, t > 80 ? " HOT" : "");
    if (fs_free_bytes("/user/data", &bytes) == 0) fs_format_size(bytes, space, sizeof(space));
    snprintf(out, n, "APFS_HEN v01.00 | SOC: %s | FREE: %s | FTP: %s",
             temp, space, sys_ftp_ok() ? "OK" : "OFF");
}

int main(void)
{
    const module_t *mods[TABS] = {
        &cheat_medic, &torrent_reaper, &toxic_monitor, &save_grave };
    char status[160] = "";
    uint64_t next_status = 0;
    int tab = 0, i, loaded = -1, running = 1;

    unsandbox();
    if (pad_init() != 0) log_msg("pad_init failed");
    if (ui_init() != 0) {
        log_msg("ui_init failed");
        pad_close();
        sceSystemServiceLoadExec("exit", NULL);
        return 1;
    }

    while (running) {
        const module_t *m = mods[tab];
        uint32_t p = ui_poll();

        if (p & ORBIS_PAD_BUTTON_L1) tab = (tab + TABS - 1) % TABS;
        if (p & ORBIS_PAD_BUTTON_R1) tab = (tab + 1) % TABS;
        m = mods[tab];
        if (tab != loaded) {
            if (m) m->refresh();
            loaded = tab;
            p = 0;
        }
        if (p & ORBIS_PAD_BUTTON_OPTIONS)
            running = !ui_confirm("Exit APFS_HEN?");
        else if (p && !(m && m->input(p)) && (p & ORBIS_PAD_BUTTON_CIRCLE))
            running = !ui_confirm("Exit APFS_HEN?");

        if (sceKernelGetProcessTime() >= next_status) {
            status_line(status, sizeof(status));
            next_status = sceKernelGetProcessTime() + 5000000ULL;
        }

        ui_clear();
        ui_draw_text(32, 24, UI_GREEN, status);
        for (i = 0; i < TABS; i++)
            ui_draw_text(32 + i * 320, 64, i == tab ? UI_YELLOW : UI_DIM, names[i]);
        ui_draw_box(16, 96, UI_W - 32, 880, names[tab]);
        if (m) m->draw();
        else ui_draw_text(48, 144, UI_RED, "MODULE NOT INSTALLED");
        ui_draw_text(32, 996, UI_DIM, m ? m->help : "");
        ui_draw_text(32, 1020, UI_DIM, "L1/R1: TAB   OPTIONS: EXIT");
        ui_flip();
    }

    ui_shutdown();
    pad_close();
    sceSystemServiceLoadExec("exit", NULL);   /* returning from main crashes */
    return 0;
}
