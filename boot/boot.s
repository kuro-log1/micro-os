/* boot.s — 1-3: 1-2의 일을 한 뒤, CPU를 64비트 롱 모드로 바꾸고 C 함수 kernel_main을 부른다 */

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

/* ---------- 64비트용 GDT: CPU에게 "이 코드는 64비트"라고 알려 주는 표 ---------- */

.align 16
gdt64:
    .quad 0x0000000000000000              /* 0x00 칸: 규칙상 비워 둔다 */
    .quad 0x00AF9A000000FFFF              /* 0x08 칸: 코드 (L 비트 = 1 → 64비트 코드) */
    .quad 0x00CF92000000FFFF              /* 0x10 칸: 데이터 */
gdt64_end:

gdt64_pointer:                            /* lgdt가 읽는 값: 표의 크기 - 1, 표의 주소 */
    .word gdt64_end - gdt64 - 1
    .quad gdt64

.set CODE_SEGMENT, 0x08                   /* GDT에서 코드 칸의 자리 */
.set DATA_SEGMENT, 0x10                   /* GDT에서 데이터 칸의 자리 */

/* ---------- 페이지 테이블: 가상 주소를 물리 주소로 번역하는 표 세 개 ---------- */

.set PAGE_SIZE,     4096                  /* 표 하나의 크기. 8바이트짜리 칸 512개 */
.set ENTRY_COUNT,   512                   /* 표 하나의 칸 수 */
.set ENTRY_SIZE,    8                     /* 칸 하나의 크기 */
.set PRESENT,       1 << 0                /* 칸의 0번 비트: 이 칸은 쓰는 칸이다 */
.set WRITABLE,      1 << 1                /* 1번 비트: 써도 된다 */
.set HUGE_PAGE,     1 << 7                /* 7번 비트: 다음 표 없이 2MB를 통째로 가리킨다 */
.set SIZE_2MB,      0x200000

/* ---------- 롱 모드를 켜는 스위치 ---------- */

.set CR4_PAE,       1 << 5                /* 8바이트짜리 칸을 쓰는 페이지 테이블 */
.set EFER_REGISTER, 0xC0000080            /* 롱 모드 설정이 든 특수 레지스터의 번호 */
.set EFER_LME,      1 << 8                /* 페이징을 켤 때 롱 모드로 들어간다 */
.set CR0_PG,        1 << 31               /* 페이징을 켠다 */

/* ---------- 스택: 높은 주소(stack_top)에서 낮은 주소 쪽으로 쌓인다 ---------- */

.set STACK_SIZE,  16 * 1024               /* 16KB */
.set STACK_ALIGN, 16                      /* C 함수 호출 규약이 요구하는 16바이트 정렬 */

.section .bss
.align PAGE_SIZE
pml4: .skip PAGE_SIZE                      /* 페이지 테이블 첫째 표 */
pdpt: .skip PAGE_SIZE                      /* 둘째 표 */
pd:   .skip PAGE_SIZE                      /* 셋째 표 */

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

    /* 1. 페이지 테이블: 0 ~ 1GB를 같은 주소로 번역한다 */
    mov  $pdpt, %eax
    or   $(PRESENT | WRITABLE), %eax
    mov  %eax, pml4                       /* 첫째 표의 0번 칸 → 둘째 표 */

    mov  $pd, %eax
    or   $(PRESENT | WRITABLE), %eax
    mov  %eax, pdpt                       /* 둘째 표의 0번 칸 → 셋째 표 */

    mov  $pd, %edi                        /* 채울 칸의 주소 */
    mov  $(PRESENT | WRITABLE | HUGE_PAGE), %eax   /* 칸에 넣을 값: 주소 0부터 */
    mov  $ENTRY_COUNT, %ecx               /* 반복할 횟수 */
fill_pd:
    mov  %eax, (%edi)                     /* 칸의 앞 4바이트 */
    movl $0, 4(%edi)                      /* 칸의 뒤 4바이트 */
    add  $ENTRY_SIZE, %edi                /* 다음 칸으로 */
    add  $SIZE_2MB, %eax                  /* 다음 2MB로 */
    loop fill_pd                          /* ecx를 1 줄이고, 0이 아니면 되풀이 */

    /* 2. 롱 모드 켜기 */
    mov  %cr4, %eax                       /* ① 8바이트짜리 칸을 쓴다 */
    or   $CR4_PAE, %eax
    mov  %eax, %cr4

    mov  $pml4, %eax                      /* ② 첫째 표의 주소를 알린다 */
    mov  %eax, %cr3

    mov  $EFER_REGISTER, %ecx             /* ③ 롱 모드를 예약한다 */
    rdmsr
    or   $EFER_LME, %eax
    wrmsr

    mov  %cr0, %eax                       /* ④ 페이징을 켠다. 이때 롱 모드도 켜진다 */
    or   $CR0_PG, %eax
    mov  %eax, %cr0

    lgdt gdt64_pointer                    /* ⑤ 64비트용 GDT를 올리고 */
    ljmpl $CODE_SEGMENT, $start64         /*    그 코드 칸의 규칙으로 점프한다 */

/* ---------- 여기부터 64비트 코드 ---------- */

.code64
start64:
    mov  $DATA_SEGMENT, %ax               /* 데이터 세그먼트를 새 GDT의 칸으로 맞춘다 */
    mov  %ax, %ds
    mov  %ax, %es
    mov  %ax, %fs
    mov  %ax, %gs
    mov  %ax, %ss

    lea  stack_top(%rip), %rsp            /* 스택을 64비트 레지스터로 다시 잡는다 */
    mov  $0, %rbp

    movl saved_magic(%rip), %edi          /* kernel_main의 첫째 인자 */
    movl saved_boot_info(%rip), %esi      /* 둘째 인자 */
    call kernel_main

halt_forever:
    hlt                                   /* 다음 인터럽트까지 쉰다 */
    jmp halt_forever                      /* 깨어나도 다시 쉬러 간다 */
