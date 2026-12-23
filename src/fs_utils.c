#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <dirent.h>
#include <unistd.h>
#include <sys/stat.h>
#include "fs_utils.h"

/* PS4 kernel is FreeBSD-based: use the FreeBSD layout, not musl's Linux one. */
struct bsd_statfs {
    uint32_t version, type;
    uint64_t flags, bsize, iosize, blocks, bfree;
    int64_t bavail;
    uint8_t rest[2344];   /* oversized on purpose */
};
/* weak: a missing symbol does not break the link; NO_STATFS=1 removes it */
#ifndef NO_STATFS
int statfs(const char *path, struct bsd_statfs *buf) __attribute__((weak));
#endif

static int is_dots(const char *n) { return !strcmp(n, ".") || !strcmp(n, ".."); }

int fs_join(char *out, size_t n, const char *dir, const char *name)
{
    int r = snprintf(out, n, "%s/%s", dir, name);
    return (r < 0 || (size_t)r >= n) ? -1 : 0;
}

int fs_exists(const char *path) { struct stat st; return stat(path, &st) == 0; }

int fs_is_dir(const char *path)
{
    struct stat st;
    return stat(path, &st) == 0 && S_ISDIR(st.st_mode);
}

int fs_mkdirs(const char *path)
{
    char tmp[FS_PATH_MAX];
    char *p;
    if (snprintf(tmp, sizeof(tmp), "%s", path) >= (int)sizeof(tmp)) return -1;
    for (p = tmp + 1; *p; p++) {
        if (*p != '/') continue;
        *p = '\0';
        mkdir(tmp, 0777);   /* parents may already exist */
        *p = '/';
    }
    if (mkdir(tmp, 0777) != 0 && errno != EEXIST) return -1;
    return fs_is_dir(tmp) ? 0 : -1;
}

static int size_rec(const char *path, uint64_t *sum, int depth)
{
    struct stat st;
    struct dirent *e;
    char child[FS_PATH_MAX];
    DIR *d;
    int rc = 0;

    if (lstat(path, &st) != 0) return -1;
    if (!S_ISDIR(st.st_mode)) { *sum += (uint64_t)st.st_size; return 0; }
    if (depth >= FS_MAX_DEPTH || !(d = opendir(path))) return -1;
    while ((e = readdir(d)) != NULL) {
        if (is_dots(e->d_name)) continue;
        if (fs_join(child, sizeof(child), path, e->d_name) || size_rec(child, sum, depth + 1))
            rc = -1;
    }
    closedir(d);
    return rc;
}

int fs_dir_size(const char *path, uint64_t *bytes)
{
    *bytes = 0;
    return size_rec(path, bytes, 0);
}

static int remove_rec(const char *path, int depth)
{
    struct stat st;
    struct dirent *e;
    char child[FS_PATH_MAX];
    DIR *d;
    int removed, rc = 0;

    if (lstat(path, &st) != 0) return -1;
    if (!S_ISDIR(st.st_mode)) return unlink(path);   /* symlinks not followed */
    if (depth >= FS_MAX_DEPTH || !(d = opendir(path))) return -1;
    do {   /* rescan: deleting while reading may skip entries */
        removed = 0;
        rewinddir(d);
        while ((e = readdir(d)) != NULL) {
            if (is_dots(e->d_name)) continue;
            if (fs_join(child, sizeof(child), path, e->d_name) || remove_rec(child, depth + 1))
                rc = -1;
            else
                removed++;
        }
    } while (removed > 0);
    closedir(d);
    return rmdir(path) ? -1 : rc;
}

int fs_remove_recursive(const char *path)
{
    if (!path || path[0] != '/' || !strchr(path + 1, '/')) return -1; /* never /data itself */
    return remove_rec(path, 0);
}

static int copy_file(const char *src, const char *dst)
{
    static char buf[65536];
    FILE *in, *out;
    size_t n;
    int rc = 0;

    if (!(in = fopen(src, "rb"))) return -1;
    if (!(out = fopen(dst, "wb"))) { fclose(in); return -1; }
    while ((n = fread(buf, 1, sizeof(buf), in)) > 0)
        if (fwrite(buf, 1, n, out) != n) { rc = -1; break; }
    if (ferror(in)) rc = -1;
    fclose(in);
    if (fclose(out) != 0) rc = -1;
    if (rc) unlink(dst);
    return rc;
}

static int copy_rec(const char *src, const char *dst, int depth)
{
    struct stat st;
    struct dirent *e;
    char s[FS_PATH_MAX], t[FS_PATH_MAX];
    DIR *d;
    int rc = 0;

    if (lstat(src, &st) != 0) return -1;
    if (S_ISREG(st.st_mode)) return copy_file(src, dst);
    if (!S_ISDIR(st.st_mode)) return 0;   /* skip links and devices */
    if (depth >= FS_MAX_DEPTH || fs_mkdirs(dst) || !(d = opendir(src))) return -1;
    while ((e = readdir(d)) != NULL) {
        if (is_dots(e->d_name)) continue;
        if (fs_join(s, sizeof(s), src, e->d_name) || fs_join(t, sizeof(t), dst, e->d_name) ||
            copy_rec(s, t, depth + 1))
            rc = -1;
    }
    closedir(d);
    return rc;
}

int fs_copy_recursive(const char *src, const char *dst)
{
    size_t n = strlen(src);
    if (!strncmp(dst, src, n) && (dst[n] == '/' || !dst[n])) return -1; /* into itself */
    return copy_rec(src, dst, 0);
}

int fs_free_bytes(const char *path, uint64_t *bytes)
{
    *bytes = 0;
#ifndef NO_STATFS
    static struct bsd_statfs sf;
    if (statfs && statfs(path, &sf) == 0 && sf.bavail >= 0) {
        *bytes = (uint64_t)sf.bavail * sf.bsize;
        return 0;
    }
#endif
    (void)path;
    return -1;
}

void fs_format_size(uint64_t b, char *out, size_t n)
{
    if (b >= (1ULL << 30)) snprintf(out, n, "%.1f GB", b / 1073741824.0);
    else snprintf(out, n, "%.1f MB", b / 1048576.0);
}

int fs_list(const char *path, char (*names)[256], int max)
{
    struct dirent *e;
    DIR *d = opendir(path);
    int n = 0;
    if (!d) return -1;
    while (n < max && (e = readdir(d)) != NULL)
        if (!is_dots(e->d_name)) snprintf(names[n++], 256, "%s", e->d_name);
    closedir(d);
    return n;
}
