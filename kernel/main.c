#include <stdint.h>
#include "kernel/bootinfo.h"
#include "kernel/smbios.h"
#include "drivers/vga.h"
#include "drivers/serial.h"
#include "drivers/keyboard.h"
#include "drivers/mouse.h"
#include "kernel/acpi.h"
#include "kernel/idt.h"
#include "kernel/pic.h"
#include "kernel/timer.h"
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

    acpi_init();   /* 펌웨어가 깔아 둔 ACPI 표에서 코어·APIC 정보 읽기 (출력만) */

    idt_init();
    pic_init();
    irq_init();
    timer_init(100);
    keyboard_init();
    mouse_init();
    __asm__ volatile("sti");

    /* 키보드 IRQ가 링 버퍼에 넣은 글자를 꺼내 화면에 에코 */
    for (;;)
        printf("%c", keyboard_getchar());
}
