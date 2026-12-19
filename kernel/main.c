/* main.c — 1-4: 화면과 시리얼 드라이버를 준비하고 같은 글을 양쪽에 보낸다 */

#include <stdint.h>
#include "drivers/vga.h"
#include "drivers/serial.h"

/* printf가 생기기 전까지 쓰는 임시 출력 */
static void print_both(const char *text) {
    for (int i = 0; text[i]; i++) {
        vga_putchar(text[i]);
        serial_putchar(text[i]);
    }
}

void kernel_main(uint64_t magic, uint64_t boot_info) {
    (void)magic;
    (void)boot_info;

    vga_init();
    serial_init();

    print_both("vga + serial ready\n");
    print_both("line 2: newline works\n");

    for (;;) __asm__ volatile("hlt");
}
