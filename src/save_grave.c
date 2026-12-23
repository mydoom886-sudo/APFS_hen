#include <stdio.h>
#include <string.h>
#include <time.h>
#include <sys/stat.h>
#include "save_grave.h"
#include "pad.h"
#include "fs_utils.h"

#define MAX_ITEMS 256
#define BACKUPS "/mnt/usb0/APFS_SAVES"

static struct item { char path[FS_PATH_MAX], label[128]; uint64_t size; time_t date; }
    items[MAX_ITEMS];
static int count, sel, restoring;
static char names[MAX_ITEMS][256], users[16][256];

static void add(const char *path, const char *label)
{
    struct item *it = &items[count];
    struct stat st;
    if (count >= MAX_ITEMS || strstr(label, ".apfs_") || stat(path, &st) ||
        !S_ISDIR(st.st_mode)) return;
    snprintf(it->path, sizeof(it->path), "%s", path);
    snprintf(it->label, sizeof(it->label), "%.127s", label);
    it->date = st.st_mtime;
    fs_dir_size(path, &it->size);
    count++;
}

static void scan(const char *root)
{
    char p[FS_PATH_MAX];
    int i, n = fs_list(root, names, MAX_ITEMS);
    for (i = 0; i < n; i++)
        if (!fs_join(p, sizeof(p), root, names[i])) add(p, names[i]);
}

static void refresh(void)
{
    char p[FS_PATH_MAX];
    int i, n;
    ui_busy("SCANNING SAVES...");
    count = sel = 0;
    if (restoring) { scan(BACKUPS); return; }
    scan("/user/data/savedata");
    n = fs_list("/user/home", users, 16);
    for (i = 0; i < n; i++) {
        snprintf(p, sizeof(p), "/user/home/%s/savedata", users[i]);
        scan(p);
    }
}

static void backup(const struct item *it)
{
    char dir[FS_PATH_MAX], p[FS_PATH_MAX], stamp[32];
    time_t now = time(NULL);
    struct tm *tm = localtime(&now);
    uint64_t avail;
    FILE *f;
    int ok = 0;

    if (!fs_is_dir("/mnt/usb0")) { ui_toast(0, "No USB drive"); return; }
    if (fs_free_bytes("/mnt/usb0", &avail) == 0 && avail < it->size) {
        ui_toast(0, "Not enough space on USB");
        return;
    }
    if (!tm || !strftime(stamp, sizeof(stamp), "%Y%m%d_%H%M%S", tm))
        snprintf(stamp, sizeof(stamp), "%ld", (long)now);
    snprintf(dir, sizeof(dir), BACKUPS "/%s_%s", stamp, it->label);
    ui_busy("BACKING UP...");
    if (!fs_exists(dir) && !fs_mkdirs(dir) && !fs_join(p, sizeof(p), dir, "data") &&
        !fs_copy_recursive(it->path, p) && !fs_join(p, sizeof(p), dir, "origin.txt") &&
        (f = fopen(p, "w")) != NULL) {   /* written last: marks a complete backup */
        ok = fputs(it->path, f) >= 0;
        if (fclose(f)) ok = 0;
    }
    ui_toast(ok, ok ? "Backup done" : "Backup failed");
}

static int restore(const char *dir)
{
    char p[FS_PATH_MAX], to[FS_PATH_MAX] = "", fresh[FS_PATH_MAX + 16],
         old[FS_PATH_MAX + 16];
    FILE *f;
    int had;

    if (fs_join(p, sizeof(p), dir, "origin.txt") || !(f = fopen(p, "r"))) return -1;
    if (!fgets(to, sizeof(to), f)) to[0] = '\0';
    fclose(f);
    if ((strncmp(to, "/user/home/", 11) && strncmp(to, "/user/data/savedata/", 20)) ||
        strstr(to, "..") || to[strlen(to) - 1] == '/') return -1;
    if (fs_join(p, sizeof(p), dir, "data") || !fs_is_dir(p)) return -1;
    snprintf(fresh, sizeof(fresh), "%s.apfs_new", to);
    snprintf(old, sizeof(old), "%s.apfs_old", to);
    if (fs_exists(fresh) || fs_exists(old)) return -1;   /* leftovers: check by FTP */
    /* copy aside first, swap only after a complete copy */
    if (fs_copy_recursive(p, fresh)) { fs_remove_recursive(fresh); return -1; }
    had = fs_exists(to);
    if (had && rename(to, old)) return -1;
    if (rename(fresh, to)) {
        if (had) rename(old, to);
        return -1;
    }
    if (had) fs_remove_recursive(old);
    return 0;
}

static int input(uint32_t p)
{
    if ((p & ORBIS_PAD_BUTTON_CROSS) && count) {
        if (!restoring) backup(&items[sel]);
        else if (ui_confirm("Overwrite the current save with this backup?")) {
            int ok;
            ui_busy("RESTORING...");
            ok = restore(items[sel].path) == 0;
            ui_toast(ok, ok ? "Restore done" : "Restore failed");
        }
    } else if ((p & ORBIS_PAD_BUTTON_SQUARE) && !restoring) {
        restoring = 1;
        refresh();
    } else if ((p & ORBIS_PAD_BUTTON_CIRCLE) && restoring) {
        restoring = 0;
        refresh();
    } else if (p & (ORBIS_PAD_BUTTON_UP | ORBIS_PAD_BUTTON_DOWN)) {
        sel = ui_move(sel, count, p);
    } else return 0;
    return 1;
}

static void row(int i, char *buf, size_t n, uint32_t *color)
{
    char size[24], date[24] = "";
    struct tm *tm = localtime(&items[i].date);
    (void)color;
    if (tm) strftime(date, sizeof(date), "%Y-%m-%d %H:%M", tm);
    fs_format_size(items[i].size, size, sizeof(size));
    snprintf(buf, n, "%-48.48s %12s  %s", items[i].label, size, date);
}

static void draw(void)
{
    ui_draw_text(48, 136, UI_GREEN, restoring ? "RESTORE (CIRCLE: BACK)" : "SAVES");
    if (!count) ui_draw_text(48, 180, UI_DIM, restoring ? "NO BACKUPS" : "NO SAVES");
    ui_list(180, count, sel, row);
}

const module_t save_grave = { .refresh = refresh, .input = input, .draw = draw,
                              .help = "CROSS: BACKUP   SQUARE: RESTORE" };
