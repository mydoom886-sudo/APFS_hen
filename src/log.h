#ifndef LOG_H
#define LOG_H
void log_msg(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
#endif
