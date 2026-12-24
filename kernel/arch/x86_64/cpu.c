#include <zeno/cpu.h>
#include <zeno/string.h>

static void cpuid(uint32_t leaf, uint32_t subleaf,
                  uint32_t *a, uint32_t *b, uint32_t *c, uint32_t *d) {
    __asm__ volatile ("cpuid"
                      : "=a"(*a), "=b"(*b), "=c"(*c), "=d"(*d)
                      : "a"(leaf), "c"(subleaf));
}

void cpu_detect(zeno_cpu_info_t *info) {
    uint32_t a, b, c, d;
    kmemset(info, 0, sizeof(*info));

    cpuid(0, 0, &a, &b, &c, &d);
    uint32_t max_leaf = a;
    kmemcpy(info->vendor + 0, &b, 4);
    kmemcpy(info->vendor + 4, &d, 4);
    kmemcpy(info->vendor + 8, &c, 4);
    info->vendor[12] = '\0';

    if (max_leaf >= 1) {
        cpuid(1, 0, &a, &b, &c, &d);
        info->stepping = a & 0xF;
        uint32_t base_model = (a >> 4) & 0xF;
        uint32_t base_family = (a >> 8) & 0xF;
        uint32_t ext_model = (a >> 16) & 0xF;
        uint32_t ext_family = (a >> 20) & 0xFF;
        info->family = base_family == 0xF ? base_family + ext_family
                                          : base_family;
        info->model = (base_family == 0x6 || base_family == 0xF)
                          ? base_model + (ext_model << 4)
                          : base_model;
        info->has_sse2 = (d >> 26) & 1;
        info->has_avx = (c >> 28) & 1;
        info->hypervisor_present = (c >> 31) & 1;
    }

    cpuid(0x80000000u, 0, &a, &b, &c, &d);
    uint32_t max_ext = a;
    if (max_ext >= 0x80000001u) {
        cpuid(0x80000001u, 0, &a, &b, &c, &d);
        info->has_nx = (d >> 20) & 1;
    }
    if (max_ext >= 0x80000004u) {
        uint32_t *brand = (uint32_t *)info->brand;
        for (uint32_t leaf = 0x80000002u; leaf <= 0x80000004u; leaf++) {
            cpuid(leaf, 0, &a, &b, &c, &d);
            *brand++ = a;
            *brand++ = b;
            *brand++ = c;
            *brand++ = d;
        }
        info->brand[48] = '\0';
        /* Trim leading spaces some CPUs report. */
        char *p = info->brand;
        while (*p == ' ')
            p++;
        if (p != info->brand) {
            size_t i = 0;
            while (p[i]) {
                info->brand[i] = p[i];
                i++;
            }
            info->brand[i] = '\0';
        }
    } else {
        kmemcpy(info->brand, "(brand string unavailable)", 27);
    }
}
