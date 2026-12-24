#!/usr/bin/env bash
# ZENO OS fault-injection test.
# Boots the ZENO_TEST_EXCEPTION build, which deliberately raises a
# breakpoint exception (int3) after IDT setup, and asserts the handler
# reports vector 3 with register context instead of triple-faulting.
set -u

ISO="${1:-build/zeno-os.iso}"
LOG="$(mktemp /tmp/zeno-exception.XXXXXX.log)"
TIMEOUT_SECONDS=20

if [ ! -f "$ISO" ]; then
    echo "FAIL: ISO not found: $ISO"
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
for marker in "[TEST] Raising deliberate breakpoint exception" \
              "[EXCEPTION] vector=3 (Breakpoint)"; do
    if grep -qF "$marker" "$LOG"; then
        echo "PASS: found marker: $marker"
    else
        echo "FAIL: missing marker: $marker"
        fail=1
    fi
done

rm -f "$LOG"
if [ "$fail" -eq 0 ]; then
    echo "EXCEPTION TEST PASSED"
else
    echo "EXCEPTION TEST FAILED"
fi
exit "$fail"
