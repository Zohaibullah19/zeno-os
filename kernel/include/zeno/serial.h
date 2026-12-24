#ifndef ZENO_SERIAL_H
#define ZENO_SERIAL_H

/* COM1 serial logging (115200 8N1). Used for boot diagnostics and the
 * automated QEMU smoke test, which captures this output. */
void serial_init(void);
void serial_putc(char c);
void serial_write(const char *s);

#endif
