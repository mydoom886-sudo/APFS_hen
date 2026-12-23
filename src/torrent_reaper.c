#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>
#include <unistd.h>
#include <sys/stat.h>
#include "torrent_reaper.h"
#include "pad.h"
#include "fs_utils.h"

#define MAX_ITEMS 256
static const char *roots[2] = {
    "/data/pkg/torrents/downloads", "/user/data/pkg/torrents/downloads" };
static struct item { char path[FS_PATH_MAX]; uint64_t size; int tail; } items[MAX_ITEMS];
static int count, sel, have_free;
static uint64_t free_b;

/* lowercase letters and digits only: "Hollow.Knight" == "Hollow Knight" */
static void norm(const char *s, char *out, size_t n)
{
    size_t k = 0;
    for (; *s && k + 1 < n; s++)
        if (isalnum((unsigned char)*s)) out[k++] = (char)tolower((unsigned char)*s);
    out[k] = '\0';
}

static int is_tail(const char *name)
{
    static const char *t[] = { "hitman2", "nba2k21", "mafia2", "hollowknight",
                               "ghostrunner", "hades", "sleepingdogs" };
    char b[256];
    size_t i;
    norm(name, b, sizeof(b));
    for (i = 0; i < sizeof(t) / sizeof(t[0]); i++)
        if (strstr(b, t[i])) return 1;
    return 0;
}

static void refresh(void)
{
    char (*names)[256] = malloc(MAX_ITEMS * 256);
    struct stat a, b;
    int r, i, n, same;

    ui_busy("MEASURING FOLDERS...");
    count = 0;
    have_free = fs_free_bytes("/user/data", &free_b) == 0;
    if (!names) return;
    /* /data and /user/data are usually one directory: list it once */
    same = !stat(roots[0], &a) && !stat(roots[1], &b) &&
           a.st_ino && a.st_ino == b.st_ino && a.st_dev == b.st_dev;
    for (r = 0; r < (same ? 1 : 2); r++) {
        n = fs_list(roots[r], names, MAX_ITEMS);
        for (i = 0; i < n && count < MAX_ITEMS; i++) {
            struct item *it = &items[count];
            if (fs_join(it->path, sizeof(it->path), roots[r], names[i]) ||
                !fs_is_dir(it->path)) continue;
            fs_dir_size(it->path, &it->size);
            it->tail = is_tail(names[i]);
            count++;
        }
    }
    free(names);
    sel = ui_move(sel, count, 0);
}

static int clean_tmp(const char *dir, int depth)
{
    char (*names)[256] = malloc(512 * 256);
    char p[FS_PATH_MAX];
    struct stat st;
    int i, n, done = 0;

    if (!names || depth >= FS_MAX_DEPTH) { free(names); return 0; }
    n = fs_list(dir, names, 512);
    for (i = 0; i < n; i++) {
        const char *ext = strrchr(names[i], '.');
        if (fs_join(p, sizeof(p), dir, names[i]) || lstat(p, &st)) continue;
        if (S_ISDIR(st.st_mode)) done += clean_tmp(p, depth + 1);
        else if (ext && (!strcasecmp(ext, ".part") || !strcasecmp(ext, ".tmp")))
            done += unlink(p) == 0;
    }
    free(names);
    return done;
}

static int input(uint32_t p)
{
    char msg[160];
    int i, ok = 0, bad = 0;

    if ((p & ORBIS_PAD_BUTTON_CROSS) && count) {
        snprintf(msg, sizeof(msg), "Delete %.50s ?", strrchr(items[sel].path, '/') + 1);
        if (ui_confirm(msg)) {
            ui_busy("DELETING...");
            ok = fs_remove_recursive(items[sel].path) == 0;
            ui_toast(ok, ok ? "Deleted" : "Delete failed");
            refresh();
        }
    } else if (p & ORBIS_PAD_BUTTON_SQUARE) {
        if (ui_confirm("Delete all .part and .tmp files? Stop downloads first.")) {
            ui_busy("CLEANING...");
            for (i = 0; i < 2; i++) ok += clean_tmp(roots[i], 0);
            snprintf(msg, sizeof(msg), "Removed %d temp files", ok);
            ui_toast(1, msg);
            refresh();
        }
    } else if (p & ORBIS_PAD_BUTTON_TRIANGLE) {
        for (i = 0; i < count; i++) ok += items[i].tail;
        snprintf(msg, sizeof(msg), "Delete ALL %d folders marked TAIL?", ok);
        if (ok && ui_confirm(msg)) {
            ui_busy("DELETING...");
            for (i = 0; i < count; i++)
                if (items[i].tail && fs_remove_recursive(items[i].path)) bad++;
            ui_toast(!bad, bad ? "Some tails not deleted" : "Tails deleted");
            refresh();
        }
    } else if (p & (ORBIS_PAD_BUTTON_UP | ORBIS_PAD_BUTTON_DOWN)) {
        sel = ui_move(sel, count, p);
    } else return 0;
    return 1;
}

static void row(int i, char *buf, size_t n, uint32_t *color)
{
    char size[24];
    fs_format_size(items[i].size, size, sizeof(size));
    snprintf(buf, n, "%-60.60s %12s %s", strrchr(items[i].path, '/') + 1, size,
             items[i].tail ? "TAIL" : "");
    if (items[i].tail) *color = UI_YELLOW;
}

static void draw(void)
{
    char s[96], size[24] = "N/A";
    int low = have_free && free_b < (80ULL << 30);
    if (have_free) fs_format_size(free_b, size, sizeof(size));
    snprintf(s, sizeof(s), "FREE: %s %s", size, low ? " WARNING: LOW SPACE" : "");
    ui_draw_text(48, 136, low ? UI_RED : UI_GREEN, s);
    if (!count) ui_draw_text(48, 180, UI_DIM, "NO DOWNLOADS");
    ui_list(180, count, sel, row);
}

const module_t torrent_reaper = { .refresh = refresh, .input = input, .draw = draw,
    .help = "CROSS: DELETE   SQUARE: CLEAN TMP   TRIANGLE: CLEAN TAILS" };
