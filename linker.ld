/* linker.ld — 1-2: 코드 뒤에 변수(.data)와 스택(.bss)을 놓는다 */

ENTRY(_start)                    /* GRUB이 뛰어들 곳 */

KERNEL_START = 1M;               /* 1MB 아래는 BIOS · 화면 메모리 · ROM이 쓴다 */
PAGE_SIZE    = 4K;               /* 읽기 · 실행 부분과 읽기 · 쓰기 부분을 페이지 단위로 가른다 */

SECTIONS {
    . = KERNEL_START;

    .text : {
        *(.multiboot2)           /* 헤더를 맨 앞에 (GRUB은 파일 앞 32KB 안에서 찾는다) */
        *(.text)                 /* 그다음 코드 */
    }

    .data ALIGN(PAGE_SIZE) : {
        *(.data)                 /* 시작 값이 있는 변수 */
    }

    .bss : {
        *(.bss)                  /* 0으로 시작하는 공간 (파일에는 크기만 적힌다) */
    }
}
