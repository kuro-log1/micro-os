#include <stdint.h>
#include "drivers/vga.h"
#include "drivers/serial.h"
#include "drivers/keyboard.h"
#include "drivers/mouse.h"
#include "drivers/ata.h"
#include "drivers/pci.h"
#include "kernel/acpi.h"
#include "kernel/bootinfo.h"
#include "kernel/smbios.h"
#include "kernel/idt.h"
#include "kernel/pic.h"
#include "kernel/timer.h"
#include "kernel/tss.h"
#include "kernel/syscall.h"
#include "kernel/file.h"
#include "kernel/usermode.h"
#include "kernel/elf.h"
#include "kernel/cpuid.h"
#include "kernel/mmap.h"
#include "mm/pmm.h"
#include "mm/vmm.h"
#include "mm/heap.h"
#include "proc/process.h"
#include "proc/scheduler.h"
#include "shell/shell.h"
#include "fs/fs.h"
#include "fs/ext2.h"
#include "lib/printf.h"

void kernel_main(uint64_t magic, uint64_t info) {

    vga_init();
    serial_init();

    klog("[boot] micro-os starting...\n");
    cpuid_log();

    bootinfo_print_firmware(magic, info);   /* GRUB이 넘겨준 부팅 정보: 펌웨어 쪽 */
    bootinfo_print_kernel(magic, info);     /* GRUB이 넘겨준 부팅 정보: 커널 쪽 */
    smbios_print();                         /* 펌웨어의 SMBIOS 표 */
    acpi_init();   /* 펌웨어가 깔아 둔 ACPI 표에서 코어·APIC 정보 읽기 (출력만) */

    idt_init();
    pic_init();
    irq_init();
    tss_init();
    syscall_init();
    timer_init(100);
    keyboard_init();
    mouse_init();
    __asm__ volatile("sti");
    tsc_calibrate();  /* PIT 1틱(10ms)으로 TSC 주파수 보정 */

    mmap_log(info);
    pmm_init(info);
    vmm_init();
    heap_init();
    file_table_init();
    pci_scan();
    ata_identify();
    fs_init();
    ext2_init();
    klog("[ext2] root dir:\n");
    ext2_dir_ls(EXT2_ROOT_INO);

    process_t *idle = process_create_idle();
    scheduler_init(idle);

    /* /init ELF 로드 후 ring 3 프로세스로 등록 */
    uint64_t init_entry, init_rsp;
    if (elf_load("init", &init_entry, &init_rsp) == 0)
        scheduler_add(process_create_user(init_entry, init_rsp));
    else
        klog("[init] WARNING: /init not found, running shell in ring 0\n");

    scheduler_add(process_create(shell_run));

    schedule();

    for (;;) __asm__ volatile("sti; hlt");
}
