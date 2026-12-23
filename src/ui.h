#ifndef APFS_UI_HEADER
#define APFS_UI_HEADER
#include <stddef.h>
#include <stdint.h>

#define UI_W 1920
#define UI_H 1080
#define UI_CHAR 16   /* 8x8 glyph at 2x scale */

/* Written as ARGB. If red and blue look swapped on your console, the buffer
 * is ABGR: swap the R and B bytes in these constants. */
#define UI_BLACK  0xFF000000u
#define UI_GREEN  0xFF00FF66u
#define UI_DIM    0xFF00803Au
#define UI_RED    0xFFFF3030u
#define UI_YELLOW 0xFFFFD000u

int  ui_init(void);
void ui_shutdown(void);
void ui_clear(void);
void ui_fill(int x, int y, int w, int h, uint32_t color);
void ui_draw_text(int x, int y, uint32_t color, const char *str);
void ui_draw_box(int x, int y, int w, int h, const char *title);
void ui_toast(int ok, const char *text);
void ui_flip(void);
int  ui_confirm(const char *question); /* 1 = CROSS, 0 = CIRCLE */
uint32_t ui_poll(void); /* newly pressed buttons, ORBIS_PAD_BUTTON_* */
void ui_busy(const char *text);
int  ui_move(int sel, int count, uint32_t pressed);
void ui_list(int y, int count, int sel,
             void (*row)(int i, char *buf, size_t n, uint32_t *color));
/* every tab implements this */
typedef struct {
    void (*refresh)(void);
    int  (*input)(uint32_t pressed);   /* 1 = consumed */
    void (*draw)(void);
    const char *help;
} module_t;
#endif
