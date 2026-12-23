#ifndef SYSINFO_H
#define SYSINFO_H
int sys_cpu_temp(void);   /* degrees C, -1 = N/A */
int sys_soc_temp(void);
int sys_ftp_ok(void);     /* 1 if 127.0.0.1:2121 accepts */
#endif
