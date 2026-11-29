/* ============================================================
 * bootinfo.c — GRUB이 넘겨준 multiboot2 부팅 정보 읽기
 *
 * GRUB은 커널로 넘어올 때
 *   eax = 0x36D76289         (multiboot2로 부팅했다는 표시)
 *   ebx = 부팅 정보의 주소     (boot.s가 저장해 kernel_main의 두 번째 인자로 넘김)
 * 를 넣어 준다. 부팅 정보는 8바이트 머리 뒤에 "태그"가 줄지어 있는 모양이다.
 *
 *   [total_size][reserved]                    8바이트 머리
 *   [type][size][내용 ...]  (8바이트 경계로 맞춤)  태그 1
 *   [type][size][내용 ...]                       태그 2
 *   ...
 *   [0][8]                                     끝 태그
 *
 * GRUB이 펌웨어(BIOS)에게서 대신 받아 온 정보와, GRUB 자신이 아는 정보
 * (커널을 올린 주소, 부팅 장치, 화면 모드)가 들어 있다.
 * 여기서는 전부 출력만 하고, 메모리 지도는 2단계의 PMM이 실제로 쓴다.
 * ============================================================ */
#include "kernel/bootinfo.h"
#include "kernel/io.h"
#include "drivers/vga.h"
#include "lib/printf.h"
#include <stdint.h>

#define MB2_BOOT_MAGIC 0x36D76289
#define IDENTITY_LIMIT 0x40000000UL   /* boot.s가 매핑한 0~1GB */

/* 태그 종류 (multiboot2 명세 3.6절) */
#define TAG_END          0
#define TAG_CMDLINE      1   /* grub.cfg의 커널 명령줄 */
#define TAG_LOADER       2   /* 부트로더 이름 */
#define TAG_MODULE       3   /* 커널과 같이 올린 파일 */
#define TAG_BASIC_MEM    4   /* 1MB 아래 / 위 메모리 크기 (KB) */
#define TAG_BOOTDEV      5   /* 부팅한 BIOS 장치 번호 */
#define TAG_MMAP         6   /* 메모리 지도 (BIOS E820 표) */
#define TAG_VBE          7   /* VESA BIOS 그래픽 정보 */
#define TAG_FRAMEBUFFER  8   /* 화면 메모리의 주소와 크기 */
#define TAG_ELF_SECTIONS 9   /* 커널 ELF의 섹션 목록 */
#define TAG_APM         10   /* 옛 전원 관리(APM) 정보 */
#define TAG_ACPI_OLD    14   /* ACPI 1.0 RSDP 사본 */
#define TAG_ACPI_NEW    15   /* ACPI 2.0+ RSDP 사본 */
#define TAG_LOAD_BASE   21   /* 커널이 실제로 올라간 물리 주소 */

typedef struct {
    uint32_t type;
    uint32_t size;          /* 머리 8바이트를 포함한 태그 길이 */
} __attribute__((packed)) tag_t;

typedef struct {
    tag_t    h;
    uint32_t mem_lower;     /* 0부터 쓸 수 있는 KB (보통 640KB 근처) */
    uint32_t mem_upper;     /* 1MB부터 이어지는 KB */
} __attribute__((packed)) tag_basic_mem_t;

typedef struct {
    tag_t    h;
    uint32_t biosdev;       /* 0x80 = 첫 하드디스크, 0xE0 근처 = CD (BIOS 번호) */
    uint32_t partition;     /* 0xFFFFFFFF = 파티션 없음 */
    uint32_t sub_partition;
} __attribute__((packed)) tag_bootdev_t;

typedef struct {
    tag_t    h;
    uint32_t entry_size;    /* 항목 하나의 크기 (보통 24) */
    uint32_t entry_version;
} __attribute__((packed)) tag_mmap_t;

typedef struct {
    uint64_t base;
    uint64_t length;
    uint32_t type;          /* 1 쓸 수 있음, 2 예약, 3 ACPI 표, 4 ACPI NVS, 5 불량 */
    uint32_t reserved;
} __attribute__((packed)) mmap_entry_t;

typedef struct {
    tag_t    h;
    uint64_t addr;          /* 화면 메모리의 물리 주소 */
    uint32_t pitch;         /* 한 줄의 바이트 수 */
    uint32_t width;         /* 텍스트 모드면 칸 수, 그래픽 모드면 픽셀 수 */
    uint32_t height;
    uint8_t  bpp;           /* 칸(픽셀) 하나의 비트 수 */
    uint8_t  fb_type;       /* 0 팔레트, 1 RGB, 2 EGA 텍스트 */
} __attribute__((packed)) tag_framebuffer_t;

typedef struct {
    tag_t    h;
    uint32_t num;           /* 섹션 수 */
    uint32_t entsize;       /* 섹션 머리 하나의 크기 (64비트 ELF는 64) */
    uint32_t shndx;         /* 섹션 이름표(.shstrtab)의 번호 */
} __attribute__((packed)) tag_elf_t;

/* 64비트 ELF 섹션 머리 (필요한 앞부분만) */
typedef struct {
    uint32_t name;          /* .shstrtab 안에서 이름이 시작하는 위치 */
    uint32_t type;
    uint64_t flags;         /* bit1 = 메모리에 올라가는 섹션(ALLOC) */
    uint64_t addr;
    uint64_t offset;
    uint64_t size;
} __attribute__((packed)) elf_shdr_t;

typedef struct {
    tag_t    h;
    uint16_t version;       /* 0x0102 = APM 1.2 */
    uint16_t cseg;
    uint32_t offset;
} __attribute__((packed)) tag_apm_t;

static const char *mmap_type_name(uint32_t t) {
    switch (t) {
    case 1:  return "usable";
    case 2:  return "reserved";
    case 3:  return "ACPI tables";
    case 4:  return "ACPI NVS";
    case 5:  return "bad RAM";
    default: return "unknown";
    }
}

static void print_mmap(tag_mmap_t *m) {
    uint64_t usable = 0;
    uint8_t *p   = (uint8_t *)m + sizeof(tag_mmap_t);
    uint8_t *end = (uint8_t *)m + m->h.size;

    printf("[boot] memory map (from BIOS E820):\n");
    for (; p + m->entry_size <= end; p += m->entry_size) {
        mmap_entry_t *e = (mmap_entry_t *)p;
        printf("[boot]   %p - %p  %s\n",
               (void *)e->base, (void *)(e->base + e->length - 1),
               mmap_type_name(e->type));
        if (e->type == 1) usable += e->length;
    }
    printf("[boot]   usable RAM: %lu KB\n", usable / 1024);
}

static void print_framebuffer(tag_framebuffer_t *f) {
    const char *kind = f->fb_type == 2 ? "EGA text" : f->fb_type == 1 ? "RGB" : "indexed";
    printf("[boot] display: %s %dx%d at 0x%lx, %d bytes per line\n",
           kind, f->width, f->height, f->addr, f->pitch);
}

static void print_elf_sections(tag_elf_t *t) {
    elf_shdr_t *sh = (elf_shdr_t *)((uint8_t *)t + sizeof(tag_elf_t));

    /* 섹션 이름표(.shstrtab)는 메모리에 안 올라와서 이름을 못 읽는다.
     * 대신 플래그로 종류를 판단한다: 실행 가능=코드, 쓰기 가능=데이터, 파일에 내용 없음=bss */
    printf("[boot] kernel sections in memory:\n");
    for (uint32_t i = 0; i < t->num; i++) {
        elf_shdr_t *s = (elf_shdr_t *)((uint8_t *)sh + i * t->entsize);
        if (!(s->flags & 0x2) || s->size == 0) continue;   /* 메모리에 안 올라가는 섹션은 건너뜀 */
        const char *kind = (s->flags & 0x4) ? "code  "
                         : (s->type == 8)   ? "bss   "
                         : (s->flags & 0x1) ? "data  " : "rodata";
        printf("[boot]   %s at 0x%x, %lu bytes\n", kind, (uint32_t)s->addr, s->size);
    }
}

static void print_bootdev(tag_bootdev_t *b) {
    const char *what = b->biosdev >= 0xE0 ? "CD-ROM"
                     : b->biosdev >= 0x80 ? "hard disk" : "floppy";
    printf("[boot] boot device: BIOS drive 0x%x (%s)", b->biosdev, what);
    if (b->partition != 0xFFFFFFFF) printf(", partition %d", b->partition);
    printf("\n");
}

/* 태그 하나가 어느 부분에 속하나: 1 = 펌웨어(BIOS)에게서 온 정보, 2 = GRUB과 커널에 대한 정보 */
static int tag_part(uint32_t type) {
    switch (type) {
    case TAG_BASIC_MEM: case TAG_BOOTDEV: case TAG_MMAP: case TAG_VBE:
    case TAG_FRAMEBUFFER: case TAG_APM: case TAG_ACPI_OLD: case TAG_ACPI_NEW:
        return 1;
    default:
        return 2;
    }
}

static void print_tags(uint64_t magic, uint64_t info, int part) {
    if (magic != MB2_BOOT_MAGIC) {
        printf("[boot] bad multiboot2 magic 0x%x\n", (uint32_t)magic);
        return;
    }
    if (info == 0 || info >= IDENTITY_LIMIT) {
        printf("[boot] boot info at %p is not mapped\n", (void *)info);
        return;
    }

    uint32_t total = *(uint32_t *)info;
    if (part == 1)
        printf("[boot] multiboot2 info at 0x%lx, %d bytes\n[boot] From the firmware (BIOS):\n", info, total);
    else
        printf("[boot] From GRUB, about the kernel itself:\n");

    /* 머리 8바이트를 건너뛰고 태그를 하나씩 따라간다 */
    uint8_t *p   = (uint8_t *)info + 8;
    uint8_t *end = (uint8_t *)info + total;

    while (p + sizeof(tag_t) <= end) {
        tag_t *t = (tag_t *)p;
        if (t->type == TAG_END) break;
        if (tag_part(t->type) != part) {           /* 이번 부분이 아닌 태그는 건너뜀 */
            p += (t->size + 7) & ~7u;
            continue;
        }

        switch (t->type) {
        case TAG_LOADER:
            printf("[boot] bootloader: %s\n", (const char *)(p + 8));
            break;
        case TAG_CMDLINE:
            printf("[boot] command line: \"%s\"\n", (const char *)(p + 8));
            break;
        case TAG_MODULE:
            printf("[boot] module at 0x%x-0x%x\n", *(uint32_t *)(p + 8), *(uint32_t *)(p + 12));
            break;
        case TAG_BASIC_MEM: {
            tag_basic_mem_t *b = (tag_basic_mem_t *)t;
            printf("[boot] memory: %d KB below 1MB, %d KB above 1MB\n",
                   b->mem_lower, b->mem_upper);
            break;
        }
        case TAG_BOOTDEV:
            print_bootdev((tag_bootdev_t *)t);
            break;
        case TAG_MMAP:
            print_mmap((tag_mmap_t *)t);
            break;
        case TAG_VBE:
            printf("[boot] VBE graphics info present\n");
            break;
        case TAG_FRAMEBUFFER:
            print_framebuffer((tag_framebuffer_t *)t);
            break;
        case TAG_ELF_SECTIONS:
            print_elf_sections((tag_elf_t *)t);
            break;
        case TAG_APM: {
            tag_apm_t *a = (tag_apm_t *)t;
            printf("[boot] APM %d.%d power management (old, replaced by ACPI)\n",
                   a->version >> 8, a->version & 0xFF);
            break;
        }
        case TAG_ACPI_OLD:
        case TAG_ACPI_NEW:
            /* 태그 안에 RSDP가 통째로 복사돼 있다. 1-10에서 메모리를 뒤져 찾는 것과 같은 내용 */
            printf("[boot] ACPI %s RSDP copy, rsdt_addr=0x%x\n",
                   t->type == TAG_ACPI_OLD ? "1.0" : "2.0+",
                   *(uint32_t *)(p + 8 + 16));   /* RSDP의 16번째 바이트부터가 rsdt_addr */
            break;
        case TAG_LOAD_BASE:
            printf("[boot] kernel loaded at physical 0x%x\n", *(uint32_t *)(p + 8));
            break;
        default:
            printf("[boot] tag %d (%d bytes) not decoded\n", t->type, t->size);
            break;
        }

        /* 다음 태그는 8바이트 경계에서 시작한다 */
        p += (t->size + 7) & ~7u;
    }
}

void bootinfo_print_firmware(uint64_t magic, uint64_t info) { print_tags(magic, info, 1); }
void bootinfo_print_kernel(uint64_t magic, uint64_t info)   { print_tags(magic, info, 2); }

/* ------------------------------------------------------------
 * 키를 누를 때까지 기다리기 (폴링)
 *
 * 아직 인터럽트가 없으므로, 키보드 컨트롤러의 상태 포트 0x64를 계속 물어본다.
 *   0x64의 bit0 = 1 → 포트 0x60에 읽을 값(스캔코드)이 있다
 * 누름(make)과 뗌(break, bit7=1)을 둘 다 받아서 버퍼를 비워 둔다.
 * 값을 남겨 두면, 나중에 키보드 인터럽트를 켰을 때 컨트롤러가 다음 신호를 못 보낼 수 있다.
 * ------------------------------------------------------------ */
static int kbc_try_read(uint8_t *out) {
    if (!(inb(0x64) & 0x01)) return 0;
    *out = inb(0x60);
    return 1;
}

/* 쌓인 값을 버린다. 16번 넘게 계속 나오면 컨트롤러가 없는 것(빈 포트는 늘 0xFF로 읽힘).
 * 리눅스 i8042_controller_check()와 같은 판단이다. */
static int kbc_flush(void) {
    uint8_t sc;
    for (int i = 0; i <= 16; i++)
        if (!kbc_try_read(&sc)) return 1;
    return 0;
}

void bootinfo_wait_key(void) {
    uint8_t sc;

    if (!kbc_flush()) {                      /* 키보드 컨트롤러가 없으면 기다릴 수 없다 */
        printf("\n-- no keyboard controller, not waiting --\n");
        return;
    }

    printf("\n-- press any key to continue --\n");

    do {                                     /* 누름(make)이 올 때까지 */
        while (!kbc_try_read(&sc)) { }
    } while (sc & 0x80);

    /* 같은 키의 뗌(break)까지 받아서 버퍼를 비운다. 오지 않아도 멈추지 않게 횟수 제한 */
    for (long i = 0; i < 50000000; i++) {
        uint8_t r;
        if (kbc_try_read(&r) && r == (uint8_t)(sc | 0x80)) break;
    }
    kbc_flush();
}

/* 한 화면을 다 읽으면 키를 눌러 다음 화면으로 (VGA는 25줄뿐이라 넘치면 위가 밀려난다) */
void bootinfo_next_page(void) {
    bootinfo_wait_key();
    vga_clear();
}
