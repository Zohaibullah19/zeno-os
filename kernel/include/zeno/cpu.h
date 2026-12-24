#ifndef ZENO_CPU_H
#define ZENO_CPU_H

#include <stdint.h>
#include <stdbool.h>

typedef struct {
    char     vendor[13];
    char     brand[49];
    uint32_t family;
    uint32_t model;
    uint32_t stepping;
    bool     has_sse2;
    bool     has_avx;
    bool     has_nx;
    bool     hypervisor_present;
} zeno_cpu_info_t;

void cpu_detect(zeno_cpu_info_t *info);

#endif
