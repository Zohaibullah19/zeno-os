#ifndef ZENO_CONSOLE_H
#define ZENO_CONSOLE_H

#include <stdint.h>
#include <stdbool.h>
#include <zeno/boot_info.h>

/* ZENO OS design tokens (docs/DESIGN.md) */
#define ZENO_COLOR_BG     0x0A1128u /* deep navy */
#define ZENO_COLOR_PANEL  0x111C3Au
#define ZENO_COLOR_ACCENT 0x00E5FFu /* electric cyan */
#define ZENO_COLOR_TEXT   0xE8EEF7u
#define ZENO_COLOR_DIM    0x8FA3BFu
#define ZENO_COLOR_OK     0x2EE6A8u
#define ZENO_COLOR_ERR    0xFF5470u

/* Framebuffer text console. Returns false when no usable framebuffer
 * was provided by the bootloader; serial logging still works. */
bool console_init(const zeno_framebuffer_t *fb);
bool console_available(void);
void console_clear(uint32_t rgb);
void console_fill_rect(int x, int y, int w, int h, uint32_t rgb);
void console_draw_text(int x, int y, const char *s, uint32_t rgb, int scale);
int  console_width(void);
int  console_height(void);

/* Scrolling log area used by kprintf after the boot banner. */
void console_log_init(int x, int y, int scale, uint32_t bg_rgb);
void console_log_putc(char c, uint32_t rgb);
void console_log_set_color(uint32_t rgb);

#endif
