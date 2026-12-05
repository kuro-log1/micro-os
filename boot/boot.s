/* boot.s — 1-2: GRUB이 준 값을 챙기고, 스택을 만들고, 화면에 "OK"를 쓴다 */

/* ---------- multiboot2 헤더: 1-1과 같다 ---------- */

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

/* ---------- GRUB이 넘겨준 값을 보관할 변수 ---------- */

.section .data
saved_magic:     .long 0                  /* eax로 받은 확인 값 (0x36D76289) */
saved_boot_info: .long 0                  /* ebx로 받은 부팅 정보 주소 */

/* ---------- 스택: 높은 주소(stack_top)에서 낮은 주소 쪽으로 쌓인다 ---------- */

.set STACK_SIZE,  16 * 1024               /* 16KB */
.set STACK_ALIGN, 16                      /* C 함수 호출 규약이 요구하는 16바이트 정렬 */

.section .bss
.align STACK_ALIGN
stack_bottom:
    .skip STACK_SIZE
stack_top:

/* ---------- 화면: 글자 화면 메모리에 쓰면 그대로 화면에 나온다 ---------- */

.set VGA_TEXT_BUFFER, 0xB8000             /* 화면 한 칸 = [글자][색] 2바이트. 왼쪽 위 칸부터 */
.set CHAR_O,          0x4F                /* 'O' */
.set CHAR_K,          0x4B                /* 'K' */
.set WHITE_ON_GREEN,  0x2F                /* 앞 4비트 2 = 초록 바탕, 뒤 4비트 F = 흰 글자 */

/* ---------- 커널의 첫 명령: GRUB이 32비트 보호 모드로 여기에 점프한다 ---------- */

.section .text
.code32
.global _start
_start:
    cli                                   /* 인터럽트를 받지 않는다 */

    mov  %eax, saved_magic                /* eax · ebx는 곧 다른 일에 쓰이니 먼저 옮겨 둔다 */
    mov  %ebx, saved_boot_info

    mov  $stack_top, %esp                 /* 스택을 쓰기 시작한다 */
    mov  $0, %ebp                         /* 함수 호출 기록의 맨 처음이라는 표시 */

    movb $CHAR_O,         VGA_TEXT_BUFFER       /* 첫째 칸: 글자 */
    movb $WHITE_ON_GREEN, VGA_TEXT_BUFFER + 1   /* 첫째 칸: 색 */
    movb $CHAR_K,         VGA_TEXT_BUFFER + 2   /* 둘째 칸: 글자 */
    movb $WHITE_ON_GREEN, VGA_TEXT_BUFFER + 3   /* 둘째 칸: 색 */

halt_forever:
    hlt                                   /* 다음 인터럽트까지 쉰다 */
    jmp halt_forever                      /* 깨어나도 다시 쉬러 간다 */
