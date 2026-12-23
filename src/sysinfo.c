#include <stdint.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include "sysinfo.h"

int sceKernelGetCpuTemperature(int *t) __attribute__((weak));
int sceKernelGetSocSensorTemperature(int sensor, int *t) __attribute__((weak));

int sys_cpu_temp(void)
{
    int t = 0;
    if (!sceKernelGetCpuTemperature || sceKernelGetCpuTemperature(&t) != 0) return -1;
    return t;
}

int sys_soc_temp(void)
{
    int t = 0;
    if (!sceKernelGetSocSensorTemperature || sceKernelGetSocSensorTemperature(0, &t) != 0)
        return -1;
    return t;
}

int sys_ftp_ok(void)
{
    /* FreeBSD sockaddr_in layout (has sin_len), unlike Linux headers */
    struct { uint8_t len, family; uint16_t port; uint32_t addr; uint8_t zero[8]; } a;
    int fd, ok;

    memset(&a, 0, sizeof(a));
    a.len = sizeof(a);
    a.family = 2;                  /* AF_INET */
    a.port = __builtin_bswap16(2121);
    a.addr = __builtin_bswap32(0x7F000001);
    if ((fd = socket(2, 1, 0)) < 0) return 0;
    /* loopback connect is accepted or refused at once */
    ok = connect(fd, (const struct sockaddr *)&a, sizeof(a)) == 0;
    close(fd);
    return ok;
}
