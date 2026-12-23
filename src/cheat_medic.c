#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>
#include <sys/stat.h>
#include "cheat_medic.h"
#include "pad.h"
#include "fs_utils.h"
#include "log.h"

#define MAX_DIR 2048
#define MAX_FOUND 1024

static char found[MAX_FOUND][128];
static int nfound, pending, fixed, failed, sel;

static int ends(const char *s, const char *suf)
{
    size_t a = strlen(s), b = strlen(suf);
    return a >= b && !strcasecmp(s + a - b, suf);
}

static int has_cusa(const char *s)
{
    for (; *s; s++)
        if (!strncasecmp(s, "CUSA", 4)) return 1;
    return 0;
}

/* two steps, so a case-only rename also works on exFAT/FAT */
static int rename_dir(const char *from, const char *to)
{
    char tmp[FS_PATH_MAX];
    if (snprintf(tmp, sizeof(tmp), "%s.apfs_tmp", from) >= (int)sizeof(tmp)) return -1;
    if (fs_exists(tmp) || rename(from, tmp)) return -1;
    if (!fs_exists(to) && !rename(tmp, to)) return 0;
    rename(tmp, from);   /* target already exists: undo */
    return -1;
}

static void walk(const char *dir, int in_cheats, int fix, int depth)
{
    char (*names)[256];
    char p[FS_PATH_MAX], q[FS_PATH_MAX];
    struct stat st;
    int i, n;

    if (depth >= FS_MAX_DEPTH || !(names = malloc(MAX_DIR * 256))) return;
    n = fs_list(dir, names, MAX_DIR);
    for (i = 0; i < n; i++) {
        char *name = names[i];
        if (fs_join(p, sizeof(p), dir, name) || lstat(p, &st)) continue;
        if (S_ISDIR(st.st_mode)) {
            const char *low = !strcmp(name, "JSON") ? "json" :
                              !strcmp(name, "SHN") ? "shn" : NULL;
            int keep = !strcasecmp(name, "json") || !strcasecmp(name, "shn") ||
                       !strcasecmp(name, "cheats");
            if (low && !fix) pending++;
            if (low && fix && !fs_join(q, sizeof(q), dir, low)) {
                if (!rename_dir(p, q)) { fixed++; strcpy(p, q); }
                else failed++;
            }
            walk(p, in_cheats || keep, fix, depth + 1);
            /* empty folders are removed only inside cheat folders */
            if (fix && in_cheats && !keep && !rmdir(p)) fixed++;
        } else {
            if (ends(name, ".json.txt") || ends(name, ".shn.txt")) {
                if (!fix) pending++;
                else {
                    strcpy(q, p);
                    q[strlen(q) - 4] = '\0';
                    if (!fs_exists(q) && !rename(p, q)) {   /* never overwrite */
                        fixed++;
                        name[strlen(name) - 4] = '\0';
                    } else failed++;
                }
            }
            if (has_cusa(name) && nfound < MAX_FOUND &&
                (ends(name, ".json") || ends(name, ".shn") || ends(name, ".mc4")))
                snprintf(found[nfound++], sizeof(found[0]), "%.127s", name);
        }
    }
    free(names);
}

static void run(int fix)
{
    ui_busy(fix ? "FIXING..." : "SCANNING...");
    nfound = pending = fixed = failed = 0;
    walk("/data/GoldHEN/cheats", 1, fix, 0);
    walk("/mnt/usb0", 0, fix, 0);
    walk("/mnt/usb1", 0, fix, 0);
}

static void refresh(void) { run(0); sel = 0; }

static int input(uint32_t p)
{
    if (p & ORBIS_PAD_BUTTON_CROSS) {
        char msg[64];
        if (!ui_confirm("Fix names and remove empty cheat folders?")) return 1;
        run(1);
        snprintf(msg, sizeof(msg), "Fixed %d items", fixed);
        if (failed) log_msg("cheat_medic: %d skipped", failed);
        ui_toast(1, msg);
        return 1;
    }
    sel = ui_move(sel, nfound, p);
    return (p & (ORBIS_PAD_BUTTON_UP | ORBIS_PAD_BUTTON_DOWN)) != 0;
}

static void row(int i, char *buf, size_t n, uint32_t *color)
{
    (void)color;
    snprintf(buf, n, "%s", found[i]);
}

static void draw(void)
{
    char s[128];
    snprintf(s, sizeof(s), "CUSA FILES: %d  TO RENAME: %d  FIXED: %d  SKIPPED: %d",
             nfound, pending, fixed, failed);
    ui_draw_text(48, 136, UI_GREEN, s);
    ui_list(180, nfound, sel, row);
}

const module_t cheat_medic = { .refresh = refresh, .input = input, .draw = draw,
                               .help = "CROSS: FIX ALL   CIRCLE: BACK" };
