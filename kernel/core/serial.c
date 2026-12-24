#include <zeno/serial.h>
#include <zeno/io.h>

#define COM1 0x3F8

void serial_init(void) {
    outb(COM1 + 1, 0x00); /* disable interrupts */
    outb(COM1 + 3, 0x80); /* enable DLAB */
    outb(COM1 + 0, 0x01); /* divisor low: 115200 baud */
    outb(COM1 + 1, 0x00); /* divisor high */
    outb(COM1 + 3, 0x03); /* 8 bits, no parity, 1 stop bit */
    outb(COM1 + 2, 0xC7); /* enable FIFO, clear queues, 14-byte threshold */
    outb(COM1 + 4, 0x0B); /* IRQs enabled, RTS/DSR set */
}

static int serial_transmit_empty(void) {
    return inb(COM1 + 5) & 0x20;
}

void serial_putc(char c) {
    if (c == '\n')
        serial_putc('\r');
    while (!serial_transmit_empty())
        cpu_relax();
    outb(COM1, (uint8_t)c);
}

void serial_write(const char *s) {
    while (*s)
        serial_putc(*s++);
}
