#include <stdint.h>
#include "kernel/bootinfo.h"
#include "kernel/smbios.h"
#include "drivers/vga.h"
#include "drivers/serial.h"
#include "kernel/idt.h"
#include "lib/printf.h"

void kernel_main(uint64_t magic, uint64_t info) {
    vga_init();
    serial_init();

    printf("============================\n");
    printf("  micro-os booted!\n");
    printf("============================\n");

    /* 1) 펌웨어(BIOS)가 알려 준 것 — GRUB이 대신 받아 넘겨줌 */
    bootinfo_print_firmware(magic, info);
    bootinfo_next_page();              /* 키를 누를 때까지 멈췄다가 화면 비우기 (1단계에서만) */

    /* 2) GRUB과 커널 자신에 대한 것, 펌웨어의 SMBIOS 표 */
    bootinfo_print_kernel(magic, info);
    smbios_print();
    bootinfo_next_page();

    idt_init();

    /* [실습] 주석을 풀면 #DE(0번) 예외 → KERNEL PANIC 화면 */
    /* volatile int one = 1, zero = 0; printf("%d\n", one / zero); */

    for (;;) __asm__ volatile("hlt");
}
