#include <stdio.h>
#include <stdarg.h>
#include <sys/stat.h>
#include "log.h"

void log_msg(const char *fmt, ...)
{
    va_list ap;
    FILE *f;
    mkdir("/data/APFS_HEN", 0777);
    f = fopen("/data/APFS_HEN/log.txt", "a");
    if (!f) return;
    va_start(ap, fmt);
    vfprintf(f, fmt, ap);
    va_end(ap);
    fputc('\n', f);
    fclose(f);
}
