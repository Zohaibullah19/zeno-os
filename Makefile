# ZENO OS build system
# Toolchain: clang (freestanding x86-64) + ld.lld + GRUB (Multiboot2)
#            + xorriso (ISO) + QEMU (run/test). See docs/TOOLCHAIN.md.

CC      := clang
LD      := ld.lld
OBJCOPY := llvm-objcopy

BUILD   := build
ISO_DIR := $(BUILD)/iso
KERNEL  := $(BUILD)/zeno-kernel.elf
ISO     := $(BUILD)/zeno-os.iso

CFLAGS := --target=x86_64-unknown-none \
          -std=c11 -O2 -g \
          -ffreestanding -fno-builtin -fno-stack-protector \
          -fno-pic -fno-pie -mno-red-zone -mcmodel=small \
          -mno-mmx -mno-sse -mno-sse2 \
          -Wall -Wextra -Werror \
          -Ikernel/include

ASFLAGS := --target=x86_64-unknown-none -Ikernel/include

LDFLAGS := -T kernel/arch/x86_64/linker.ld -nostdlib

C_SOURCES := \
    kernel/core/main.c \
    kernel/core/serial.c \
    kernel/core/console.c \
    kernel/core/printk.c \
    kernel/core/panic.c \
    kernel/core/string.c \
    kernel/core/selftest.c \
    kernel/sched/thread.c \
    kernel/mm/pmm.c \
    kernel/mm/heap.c \
    kernel/arch/x86_64/boot_mb2.c \
    kernel/arch/x86_64/cpu.c \
    kernel/arch/x86_64/gdt.c \
    kernel/arch/x86_64/idt.c \
    kernel/arch/x86_64/irq.c \
    kernel/arch/x86_64/timer.c \
    kernel/arch/x86_64/vmm.c

ASM_SOURCES := \
    kernel/arch/x86_64/entry.S \
    kernel/arch/x86_64/exceptions.S \
    kernel/arch/x86_64/irq_stubs.S

OBJECTS := $(patsubst %.c,$(BUILD)/%.o,$(C_SOURCES)) \
           $(patsubst %.S,$(BUILD)/%.o,$(ASM_SOURCES))

QEMU := qemu-system-x86_64
QEMU_FLAGS := -M q35 -m 256M -cdrom $(ISO) -boot d \
              -serial stdio -no-reboot -no-shutdown

.PHONY: all build iso run test test-exception clean help
all: iso

build: $(KERNEL)

$(BUILD)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(EXTRA_CFLAGS) -c $< -o $@

$(BUILD)/%.o: %.S
	@mkdir -p $(dir $@)
	$(CC) $(ASFLAGS) -c $< -o $@

$(KERNEL): $(OBJECTS) kernel/arch/x86_64/linker.ld
	$(LD) $(LDFLAGS) $(OBJECTS) -o $@

iso: $(ISO)

$(ISO): $(KERNEL) boot/grub.cfg
	@mkdir -p $(ISO_DIR)/boot/grub
	cp $(KERNEL) $(ISO_DIR)/boot/zeno-kernel.elf
	cp boot/grub.cfg $(ISO_DIR)/boot/grub/grub.cfg
	grub-mkrescue -o $(ISO) $(ISO_DIR) 2>/dev/null
	@echo "ISO ready: $(ISO)"

run: iso
	$(QEMU) $(QEMU_FLAGS)

# Automated smoke test: boot in QEMU, capture serial output, assert the
# Phase 3 milestone lines and the absence of a panic.
test: iso
	bash ./tests/qemu-smoke-test.sh $(ISO)

# Fault-injection test: rebuild with a deliberate breakpoint exception
# and assert the IDT handler reports it instead of triple-faulting.
test-exception:
	$(MAKE) clean
	$(MAKE) iso EXTRA_CFLAGS=-DZENO_TEST_EXCEPTION
	bash ./tests/qemu-exception-test.sh $(ISO)
	$(MAKE) clean
	$(MAKE) iso

clean:
	rm -rf $(BUILD)

help:
	@echo "make build           Compile the kernel ELF"
	@echo "make iso             Build the bootable ISO image"
	@echo "make run             Boot ZENO OS in QEMU (serial on stdio)"
	@echo "make test            QEMU smoke test (serial assertions)"
	@echo "make test-exception  Deliberate-exception IDT test"
	@echo "make clean           Remove build artifacts"
