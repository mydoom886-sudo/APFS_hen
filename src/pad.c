#include <string.h>
#include <orbis/libkernel.h>
#include <orbis/UserService.h>
#include "pad.h"
#include "log.h"

static int handle = -1;
static uint32_t last_raw, stable;
static uint64_t next_repeat;

int pad_init(void)
{
    int user = -1;
    sceUserServiceInitialize(NULL);
    if (sceUserServiceGetInitialUser(&user) < 0) return -1;
    if (scePadInit() < 0) return -1;
    handle = scePadOpen(user, 0 /* standard port */, 0, NULL);
    if (handle < 0) { log_msg("scePadOpen: 0x%08x", handle); return -1; }
    return 0;
}

uint32_t pad_poll(void)
{
    OrbisPadData data;
    uint32_t raw, pressed = 0;
    uint64_t now = sceKernelGetProcessTime();

    if (handle < 0) return 0;
    memset(&data, 0, sizeof(data));
    if (scePadReadState(handle, &data) < 0) {
        last_raw = stable = 0;
        return 0;
    }
    raw = data.buttons;
    if (raw == last_raw && raw != stable) {   /* two equal samples */
        pressed = raw & ~stable;
        stable = raw;
        next_repeat = now + 400000;
    } else if ((stable & (ORBIS_PAD_BUTTON_UP | ORBIS_PAD_BUTTON_DOWN)) && now >= next_repeat) {
        pressed = stable & (ORBIS_PAD_BUTTON_UP | ORBIS_PAD_BUTTON_DOWN);
        next_repeat = now + 100000;
    }
    last_raw = raw;
    return pressed;
}

void pad_close(void)
{
    if (handle >= 0) scePadClose(handle);
    handle = -1;
}
