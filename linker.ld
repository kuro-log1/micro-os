/* linker.ld — 1-1: 커널을 메모리 1MB부터 놓는다 */

ENTRY(_start)                    /* GRUB이 뛰어들 곳 */

KERNEL_START = 1M;               /* 1MB 아래는 BIOS · 화면 메모리 · ROM이 쓴다 */

SECTIONS {
    . = KERNEL_START;

    .text : {
        *(.multiboot2)           /* 헤더를 맨 앞에 (GRUB은 파일 앞 32KB 안에서 찾는다) */
        *(.text)                 /* 그다음 코드 */
    }
}
