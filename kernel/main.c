/* main.c — 커널의 C 코드가 시작하는 곳 */
#include <stdint.h>
#include "drivers/vga.h"
#include "drivers/serial.h"
#include "lib/printf.h"

/* boot.s가 부른다. magic과 boot_info는 GRUB이 건네준 값 (1-6부터 쓴다) */
void kernel_main(uint64_t magic, uint64_t boot_info) {
    (void)magic;
    (void)boot_info;

    vga_init();
    serial_init();

    printf("============================\n");
    printf("  micro-os booted!\n");
    printf("============================\n");

    for (;;) __asm__ volatile("hlt");
}
