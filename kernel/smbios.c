/* ============================================================
 * smbios.c — SMBIOS 표 읽기 (제조사·제품·CPU·RAM 모듈)
 *
 * SMBIOS는 펌웨어가 "이 컴퓨터가 무엇인지"를 사람이 읽을 글자로 적어 둔 표다.
 * 리눅스의 dmidecode 명령이 보여 주는 내용이 이것이다.
 * ACPI처럼 위치가 정해져 있지 않아서, BIOS 영역 0xF0000~0xFFFFF를
 * 16바이트 간격으로 훑으며 서명 "_SM_" 을 찾는다.
 *
 *   입구(entry point, "_SM_")  ── 표 주소, 길이, 구조체 개수
 *     └─▶ 구조체들이 줄지어 있음:
 *           [type][length][handle][정해진 칸 ...][문자열 1\0 문자열 2\0 ... \0]
 *            문자열은 "몇 번째 문자열"이라는 번호(1부터)로 가리킨다. 0이면 없음.
 *
 * 주소(포트, IRQ)는 들어 있지 않다. 장치를 다루는 데 쓰는 정보가 아니라 설명서다.
 * ============================================================ */
#include "kernel/smbios.h"
#include "lib/printf.h"
#include <stdint.h>

typedef struct {
    char     anchor[4];        /* "_SM_" */
    uint8_t  checksum;         /* 입구 전체(length 바이트) 합이 0 */
    uint8_t  length;
    uint8_t  major, minor;     /* SMBIOS 버전 */
    uint16_t max_struct_size;
    uint8_t  revision;
    uint8_t  formatted[5];
    char     anchor2[5];       /* "_DMI_" */
    uint8_t  checksum2;
    uint16_t table_length;     /* 구조체 전체의 바이트 수 */
    uint32_t table_addr;       /* 구조체들이 시작하는 물리 주소 */
    uint16_t struct_count;
    uint8_t  bcd_revision;
} __attribute__((packed)) smbios_entry_t;

typedef struct {
    uint8_t  type;
    uint8_t  length;           /* 정해진 칸까지의 길이 (문자열 부분은 제외) */
    uint16_t handle;
} __attribute__((packed)) smbios_hdr_t;

static int checksum_ok(const void *p, uint32_t len) {
    const uint8_t *b = p;
    uint8_t sum = 0;
    for (uint32_t i = 0; i < len; i++) sum += b[i];
    return sum == 0;
}

static smbios_entry_t *find_entry(void) {
    for (uint64_t a = 0xF0000; a < 0x100000; a += 16) {
        const char *c = (const char *)a;
        if (c[0] == '_' && c[1] == 'S' && c[2] == 'M' && c[3] == '_') {
            smbios_entry_t *e = (smbios_entry_t *)a;
            if (checksum_ok(e, e->length)) return e;
        }
    }
    return 0;
}

/* 구조체 뒤 문자열 영역에서 n번째(1부터) 문자열 찾기 */
static const char *str_at(smbios_hdr_t *h, uint8_t n) {
    if (n == 0) return "-";
    const char *s = (const char *)h + h->length;
    while (--n) {
        while (*s) s++;
        s++;
        if (*s == 0) return "?";        /* 문자열이 모자람 */
    }
    return s;
}

/* 다음 구조체: 정해진 칸 뒤 문자열들이 끝나는 "\0\0" 다음 */
static smbios_hdr_t *next(smbios_hdr_t *h) {
    const char *s = (const char *)h + h->length;
    while (s[0] || s[1]) s++;
    return (smbios_hdr_t *)(s + 2);
}

static uint8_t  u8 (smbios_hdr_t *h, int off) { return ((uint8_t *)h)[off]; }
static uint16_t u16(smbios_hdr_t *h, int off) { return *(uint16_t *)((uint8_t *)h + off); }
static uint32_t u32(smbios_hdr_t *h, int off) { return *(uint32_t *)((uint8_t *)h + off); }

void smbios_print(void) {
    smbios_entry_t *e = find_entry();
    if (!e) {
        printf("[boot] SMBIOS not found\n");
        return;
    }
    printf("[boot] SMBIOS %d.%d at %p: %d structures, %d bytes at 0x%x\n",
           e->major, e->minor, (void *)e, e->struct_count, e->table_length, e->table_addr);

    smbios_hdr_t *h   = (smbios_hdr_t *)(uint64_t)e->table_addr;
    uint8_t      *end = (uint8_t *)h + e->table_length;

    for (int i = 0; i < e->struct_count && (uint8_t *)h + 4 <= end; i++) {
        if (h->type == 127) break;                 /* 끝 표시 */

        switch (h->type) {
        case 0:   /* BIOS 정보 */
            printf("[boot]   BIOS: %s, version %s (%s)\n",
                   str_at(h, u8(h, 4)), str_at(h, u8(h, 5)), str_at(h, u8(h, 8)));
            break;
        case 1:   /* 시스템 정보 */
            printf("[boot]   system: %s %s, version %s\n",
                   str_at(h, u8(h, 4)), str_at(h, u8(h, 5)), str_at(h, u8(h, 6)));
            break;
        case 3:   /* 본체(케이스) */
            printf("[boot]   chassis: %s, type %d\n", str_at(h, u8(h, 4)), u8(h, 5) & 0x7F);
            break;
        case 4:   /* CPU 소켓 */
            printf("[boot]   CPU socket %s: %s %s, max %d MHz\n",
                   str_at(h, u8(h, 4)), str_at(h, u8(h, 7)), str_at(h, u8(h, 0x10)),
                   u16(h, 0x14));
            break;
        case 8:   /* 바깥으로 나온 포트(커넥터) */
            printf("[boot]   port: %s / %s, type %d\n",
                   str_at(h, u8(h, 4)), str_at(h, u8(h, 6)), u8(h, 8));
            break;
        case 16:  /* 메모리 슬롯 묶음 */
            printf("[boot]   memory array: max %lu MB, %d slot(s)\n",
                   (uint64_t)u32(h, 7) / 1024, u16(h, 0xD));
            break;
        case 17: { /* 메모리 모듈 하나 */
            uint16_t sz = u16(h, 0x0C);
            uint32_t mb = (sz == 0x7FFF && h->length > 0x1F) ? u32(h, 0x1C)
                        : (sz & 0x8000) ? (sz & 0x7FFF) / 1024 : sz;
            printf("[boot]   memory module %s: %d MB", str_at(h, u8(h, 0x10)), mb);
            if (h->length > 0x15 && u16(h, 0x15)) printf(", %d MT/s", u16(h, 0x15));
            if (h->length > 0x17) printf(", maker %s", str_at(h, u8(h, 0x17)));
            printf("\n");
            break;
        }
        default:
            break;
        }
        h = next(h);
    }

    /* 표에 있지만 위에서 풀지 않은 종류의 목록 */
    printf("[boot]   structure types:");
    h = (smbios_hdr_t *)(uint64_t)e->table_addr;
    for (int i = 0; i < e->struct_count && (uint8_t *)h + 4 <= end; i++) {
        printf(" %d", h->type);
        if (h->type == 127) break;
        h = next(h);
    }
    printf("\n");
}
