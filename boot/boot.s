/* boot.s — 1-1: GRUB이 알아보는 커널을 만들고, 들어오면 멈춘다 */

/* ---------- multiboot2 헤더: GRUB에게 "나는 multiboot2 커널"이라고 알린다 ---------- */

.set MULTIBOOT2_MAGIC, 0xE85250D6         /* multiboot2 규약이 정한 값 */
.set ARCH_I386,        0                  /* 32비트 x86 */
.set HEADER_LENGTH,    header_end - header_start
.set CHECKSUM,         -(MULTIBOOT2_MAGIC + ARCH_I386 + HEADER_LENGTH)   /* 네 값의 합이 0이 되게 */

.set END_TAG_TYPE,     0                  /* 종료 태그: 더 요청할 것이 없다 */
.set END_TAG_FLAGS,    0
.set END_TAG_SIZE,     8

.set HEADER_ALIGN,     8                  /* GRUB은 헤더가 8바이트 경계에서 시작하길 요구해요 */

.section .multiboot2
.align HEADER_ALIGN
header_start:
    .long MULTIBOOT2_MAGIC
    .long ARCH_I386
    .long HEADER_LENGTH
    .long CHECKSUM

    .short END_TAG_TYPE
    .short END_TAG_FLAGS
    .long  END_TAG_SIZE
header_end:

/* ---------- 커널의 첫 명령: GRUB이 32비트 보호 모드로 여기에 점프한다 ---------- */

.section .text
.code32
.global _start
_start:
    cli                                   /* 인터럽트를 받지 않는다 */
halt_forever:
    hlt                                   /* 다음 인터럽트까지 쉰다 */
    jmp halt_forever                      /* 깨어나도 다시 쉬러 간다 */
