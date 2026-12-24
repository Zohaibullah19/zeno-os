#ifndef ZENO_BOOT_MB2_H
#define ZENO_BOOT_MB2_H

#include <zeno/boot_info.h>
#include <stdint.h>
#include <stdbool.h>

bool mb2_parse(uint32_t magic, uint32_t info_addr, zeno_boot_info_t *out);

#endif
