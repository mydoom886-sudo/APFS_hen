#ifndef FS_UTILS_H
#define FS_UTILS_H
#include <stddef.h>
#include <stdint.h>

#define FS_PATH_MAX 1024
#define FS_MAX_DEPTH 32

int fs_join(char *out, size_t n, const char *dir, const char *name); /* -1 if truncated */
int fs_exists(const char *path);
int fs_is_dir(const char *path);
int fs_mkdirs(const char *path);
int fs_dir_size(const char *path, uint64_t *bytes);
int fs_remove_recursive(const char *path);
int fs_copy_recursive(const char *src, const char *dst);
int fs_free_bytes(const char *path, uint64_t *bytes);
int fs_list(const char *path, char (*names)[256], int max); /* count, -1 = no dir */
void fs_format_size(uint64_t bytes, char *out, size_t n);
#endif
