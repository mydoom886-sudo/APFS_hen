#ifndef PAD_H
#define PAD_H
#include <stdint.h>
#include <orbis/Pad.h>

int      pad_init(void);
uint32_t pad_poll(void);   /* debounced edges, auto-repeat for UP/DOWN */
void     pad_close(void);
#endif
