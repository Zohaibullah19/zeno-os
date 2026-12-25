#include <zeno/console.h>
#include <zeno/font8x16.h>
#include <zeno/string.h>

static zeno_framebuffer_t fb;
static bool fb_ok = false;

static int log_x0, log_y0, log_scale;
static int log_col, log_row;
static uint32_t log_bg = ZENO_COLOR_PANEL;
static uint32_t log_color = ZENO_COLOR_TEXT;

static uint32_t pack_color(uint32_t rgb) {
    uint32_t r = (rgb >> 16) & 0xFF;
    uint32_t g = (rgb >> 8) & 0xFF;
    uint32_t b = rgb & 0xFF;
    /* Scale 8-bit channels into the framebuffer's channel widths. */
    if (fb.red_size < 8)   r >>= (8 - fb.red_size);
    if (fb.green_size < 8) g >>= (8 - fb.green_size);
    if (fb.blue_size < 8)  b >>= (8 - fb.blue_size);
    return (r << fb.red_shift) | (g << fb.green_shift) | (b << fb.blue_shift);
}

static void put_pixel(int x, int y, uint32_t packed) {
    if (x < 0 || y < 0 || x >= (int)fb.width || y >= (int)fb.height)
        return;
    uint8_t *row = (uint8_t *)(uintptr_t)fb.address + (size_t)y * fb.pitch;
    if (fb.bpp == 32) {
        ((uint32_t *)row)[x] = packed;
    } else if (fb.bpp == 24) {
        row[x * 3 + 0] = (uint8_t)(packed & 0xFF);
        row[x * 3 + 1] = (uint8_t)((packed >> 8) & 0xFF);
        row[x * 3 + 2] = (uint8_t)((packed >> 16) & 0xFF);
    } else if (fb.bpp == 16) {
        ((uint16_t *)row)[x] = (uint16_t)packed;
    }
}

bool console_init(const zeno_framebuffer_t *info) {
    if (!info || !info->present || info->address == 0 ||
        info->width == 0 || info->height == 0)
        return false;
    if (info->bpp != 32 && info->bpp != 24 && info->bpp != 16)
        return false;
    fb = *info;
    fb_ok = true;
    return true;
}

bool console_available(void) { return fb_ok; }
int console_width(void)  { return fb_ok ? (int)fb.width : 0; }
int console_height(void) { return fb_ok ? (int)fb.height : 0; }

void console_fill_rect(int x, int y, int w, int h, uint32_t rgb) {
    if (!fb_ok) return;
    uint32_t packed = pack_color(rgb);
    for (int yy = y; yy < y + h; yy++)
        for (int xx = x; xx < x + w; xx++)
            put_pixel(xx, yy, packed);
}

void console_clear(uint32_t rgb) {
    if (!fb_ok) return;
    console_fill_rect(0, 0, (int)fb.width, (int)fb.height, rgb);
}

static void draw_glyph(int x, int y, char c, uint32_t rgb, int scale) {
    if (c < 32 || c > 126)
        c = '?';
    const unsigned char *glyph = font8x16[c - 32];
    uint32_t packed = pack_color(rgb);
    for (int row = 0; row < 16; row++) {
        for (int col = 0; col < 8; col++) {
            if (glyph[row] & (0x80 >> col)) {
                for (int dy = 0; dy < scale; dy++)
                    for (int dx = 0; dx < scale; dx++)
                        put_pixel(x + col * scale + dx,
                                  y + row * scale + dy, packed);
            }
        }
    }
}

void console_draw_text(int x, int y, const char *s, uint32_t rgb, int scale) {
    if (!fb_ok) return;
    int cx = x;
    while (*s) {
        draw_glyph(cx, y, *s, rgb, scale);
        cx += 8 * scale;
        s++;
    }
}

void console_log_init(int x, int y, int scale, uint32_t bg_rgb) {
    log_x0 = x;
    log_y0 = y;
    log_scale = scale;
    log_bg = bg_rgb;
    log_col = 0;
    log_row = 0;
}

/* Scroll the log area up by one text line (pixel copy) and clear the
 * bottom line. Phase 2 boot output is longer than one screen. */
static void console_log_scroll(int char_h, int max_row) {
    int width = (int)fb.width - log_x0 - 32;
    int height = max_row * char_h;
    if (fb.bpp == 32) {
        for (int y = 0; y < height - char_h; y++) {
            uint32_t *dst = (uint32_t *)((uint8_t *)(uintptr_t)fb.address +
                            (size_t)(log_y0 + y) * fb.pitch) + log_x0;
            uint32_t *src = (uint32_t *)((uint8_t *)(uintptr_t)fb.address +
                            (size_t)(log_y0 + y + char_h) * fb.pitch) +
                            log_x0;
            for (int x = 0; x < width; x++)
                dst[x] = src[x];
        }
    }
    console_fill_rect(log_x0, log_y0 + height - char_h, width, char_h,
                      log_bg);
}

void console_log_set_color(uint32_t rgb) { log_color = rgb; }

void console_log_putc(char c, uint32_t rgb) {
    if (!fb_ok) return;
    int char_w = 8 * log_scale;
    int char_h = 16 * log_scale;
    int max_col = ((int)fb.width - 32 - log_x0) / char_w;
    int max_row = ((int)fb.height - log_y0 - 16) / char_h;

    if (c == '\n') {
        log_col = 0;
        log_row++;
        if (log_row >= max_row) {
            console_log_scroll(char_h, max_row);
            log_row = max_row - 1;
        }
        return;
    }
    if (c == '\r')
        return;
    if (log_col >= max_col) {
        log_col = 0;
        log_row++;
        if (log_row >= max_row) {
            console_log_scroll(char_h, max_row);
            log_row = max_row - 1;
        }
    }
    draw_glyph(log_x0 + log_col * char_w, log_y0 + log_row * char_h,
               c, rgb, log_scale);
    log_col++;
    (void)log_color;
}
