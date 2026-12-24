#!/usr/bin/env bash
# ZENO OS QEMU smoke test.
# Boots the ISO headlessly, captures COM1 serial output, and asserts
# the Phase 1 milestone markers. The kernel halts after init, so QEMU
# is stopped by timeout once the expected output has had time to print.
set -u

ISO="${1:-build/zeno-os.iso}"
LOG="$(mktemp /tmp/zeno-serial.XXXXXX.log)"
TIMEOUT_SECONDS=20

if [ ! -f "$ISO" ]; then
    echo "FAIL: ISO not found: $ISO (run 'make iso' first)"
    exit 1
fi
if ! command -v qemu-system-x86_64 >/dev/null 2>&1; then
    echo "FAIL: qemu-system-x86_64 not installed (see docs/TOOLCHAIN.md)"
    exit 1
fi

timeout "$TIMEOUT_SECONDS" qemu-system-x86_64 \
    -M q35 -m 256M \
    -cdrom "$ISO" -boot d \
    -display none -serial "file:$LOG" \
    -no-reboot -no-shutdown >/dev/null 2>&1

echo "----- serial output -----"
cat "$LOG"
echo "-------------------------"

fail=0
for marker in "ZENO OS Kernel" "System initialization successful."; do
    if grep -qF "$marker" "$LOG"; then
        echo "PASS: found marker: $marker"
    else
        echo "FAIL: missing marker: $marker"
        fail=1
    fi
done

if grep -qF "[PANIC]" "$LOG"; then
    echo "FAIL: kernel panicked during boot"
    fail=1
else
    echo "PASS: no panic during boot"
fi

if grep -qF "[EXCEPTION]" "$LOG"; then
    echo "FAIL: unexpected CPU exception during boot"
    fail=1
else
    echo "PASS: no unexpected CPU exception"
fi

rm -f "$LOG"
if [ "$fail" -eq 0 ]; then
    echo "SMOKE TEST PASSED"
else
    echo "SMOKE TEST FAILED"
fi
exit "$fail"
