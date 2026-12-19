/* linker.ld — 1-4: 1-3과 같다. C 파일이 늘어도 섹션 이름으로 모아서 고칠 것이 없다 */

ENTRY(_start)                    /* GRUB이 뛰어들 곳 */

KERNEL_START = 1M;               /* 1MB 아래는 BIOS · 화면 메모리 · ROM이 쓴다 */
PAGE_SIZE    = 4K;               /* 권한이 다른 부분을 페이지 단위로 가른다 */

SECTIONS {
    . = KERNEL_START;

    .text : {
        *(.multiboot2)           /* 헤더를 맨 앞에 (GRUB은 파일 앞 32KB 안에서 찾는다) */
        *(.text*)                /* boot.s와 C 파일들의 코드 */
    }

    .rodata ALIGN(PAGE_SIZE) : {
        *(.rodata*)              /* C의 문자열 상수 (읽기만) */
    }

    .data ALIGN(PAGE_SIZE) : {
        *(.data*)                /* 시작 값이 있는 변수, GDT */
    }

    .bss ALIGN(PAGE_SIZE) : {
        *(COMMON)                /* C에서 시작 값 없이 만든 전역 변수 */
        *(.bss*)                 /* 페이지 테이블과 스택 (파일에는 크기만 적힌다) */
    }

    . = ALIGN(PAGE_SIZE);
    _kernel_end = .;             /* 커널이 끝나는 주소 (2단계의 메모리 관리가 쓴다) */
}
