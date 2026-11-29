/* ============================================================
 * acpi.c — ACPI 표 읽기 (RSDP → RSDT/XSDT → MADT)
 *
 * ACPI 표는 CPU가 아니라 펌웨어(BIOS)가 부팅 때 메모리에 깔아 둔다.
 * 커널은 입구(RSDP)를 찾아 표를 따라가며 해석만 한다.
 *
 *   RSDP ("RSD PTR ")          BIOS 영역 0xE0000~0xFFFFF 어딘가
 *     └─▶ RSDT (32비트 주소 목록) 또는 XSDT (64비트 주소 목록)
 *           ├─▶ FACP = FADT     옛 장치 비트, DSDT 주소
 *           │      └─▶ DSDT     메인보드 장치 목록 (AML 바이트코드)
 *           ├─▶ HPET, ...        (이름만 출력)
 *           └─▶ APIC = MADT      코어 목록, Local APIC / I/O APIC 주소
 *
 * 지금은 1GB 아이덴티티 매핑(boot.s)만 있으므로 1GB 밖의 표는 읽지 않는다.
 * ============================================================ */
#include "kernel/acpi.h"
#include "kernel/io.h"
#include "lib/printf.h"
#include <stdint.h>

#define IDENTITY_LIMIT 0x40000000UL   /* boot.s가 매핑한 0~1GB */

/* ---------- 표 구조 (펌웨어가 정한 바이트 배치 그대로) ---------- */

typedef struct {
    char     signature[8];   /* "RSD PTR " */
    uint8_t  checksum;       /* 앞 20바이트 합이 0이 되게 */
    char     oem_id[6];
    uint8_t  revision;       /* 0 = ACPI 1.0, 2 이상 = 2.0+ (XSDT 있음) */
    uint32_t rsdt_addr;
    /* 아래는 revision >= 2 일 때만 */
    uint32_t length;
    uint64_t xsdt_addr;
    uint8_t  ext_checksum;   /* 36바이트 전체 합이 0이 되게 */
    uint8_t  reserved[3];
} __attribute__((packed)) rsdp_t;

/* 모든 ACPI 표가 공통으로 시작하는 36바이트 머리 */
typedef struct {
    char     signature[4];   /* "RSDT", "XSDT", "APIC", "FACP" ... */
    uint32_t length;         /* 머리를 포함한 표 전체 길이 */
    uint8_t  revision;
    uint8_t  checksum;       /* 표 전체 합이 0이 되게 */
    char     oem_id[6];
    char     oem_table_id[8];
    uint32_t oem_revision;
    uint32_t creator_id;
    uint32_t creator_revision;
} __attribute__((packed)) sdt_header_t;

/* MADT: 머리 + Local APIC 주소 + 플래그 + 가변 길이 항목들 */
typedef struct {
    sdt_header_t h;
    uint32_t     lapic_addr;
    uint32_t     flags;      /* bit0: 옛 PIC(8259)도 있음 */
} __attribute__((packed)) madt_t;

/* MADT 항목 공통 머리: 종류와 길이 */
typedef struct {
    uint8_t type;
    uint8_t length;
} __attribute__((packed)) madt_entry_t;

#define MADT_LAPIC          0   /* 코어 하나 */
#define MADT_IOAPIC         1   /* I/O APIC 하나 */
#define MADT_ISO            2   /* 인터럽트 번호 재지정 (예: IRQ0 → GSI 2) */
#define MADT_LAPIC_OVERRIDE 5   /* 64비트 Local APIC 주소 */

static acpi_info_t info;

/* 바이트를 모두 더한 값의 하위 8비트가 0이면 올바른 표 */
static int checksum_ok(const void *p, uint32_t len) {
    const uint8_t *b = p;
    uint8_t sum = 0;
    for (uint32_t i = 0; i < len; i++) sum += b[i];
    return sum == 0;
}

static int sig_eq(const char *a, const char *b, int n) {
    for (int i = 0; i < n; i++)
        if (a[i] != b[i]) return 0;
    return 1;
}

static void print_sig(const char *s, int n) {
    for (int i = 0; i < n; i++) printf("%c", s[i]);
}

/* [start, end) 범위를 16바이트 간격으로 훑으며 "RSD PTR " 를 찾는다 */
static rsdp_t *scan_rsdp(uint64_t start, uint64_t end) {
    for (uint64_t a = start; a + 20 <= end; a += 16) {
        rsdp_t *r = (rsdp_t *)a;
        if (sig_eq(r->signature, "RSD PTR ", 8) && checksum_ok(r, 20))
            return r;
    }
    return 0;
}

static rsdp_t *find_rsdp(void) {
    /* 1) EBDA의 첫 1KB — 시작 세그먼트가 0x40E에 적혀 있다 */
    uintptr_t bda = 0x40E;
    __asm__("" : "+r"(bda));   /* gcc가 낮은 주소 읽기를 '범위 밖 배열'로 오해해 경고하지 않게 */
    uint64_t ebda = (uint64_t)(*(volatile uint16_t *)bda) << 4;
    if (ebda) {
        rsdp_t *r = scan_rsdp(ebda, ebda + 1024);
        if (r) return r;
    }
    /* 2) BIOS 읽기 전용 영역 */
    return scan_rsdp(0xE0000, 0x100000);
}

static void parse_madt(madt_t *m) {
    info.lapic_addr = m->lapic_addr;
    printf("[acpi] MADT: Local APIC at 0x%x, legacy PIC %s\n",
           m->lapic_addr, (m->flags & 1) ? "present" : "absent");

    uint8_t *p   = (uint8_t *)m + sizeof(madt_t);
    uint8_t *end = (uint8_t *)m + m->h.length;

    while (p + sizeof(madt_entry_t) <= end) {
        madt_entry_t *e = (madt_entry_t *)p;
        if (e->length < 2) break;   /* 깨진 표: 무한 루프 방지 */

        switch (e->type) {
        case MADT_LAPIC: {
            uint8_t  apic_id = p[3];
            uint32_t flags   = *(uint32_t *)(p + 4);
            /* bit0 = 켜져 있음, bit1 = 켤 수 있음 */
            if ((flags & 0x3) && info.cpu_count < 64)
                info.apic_ids[info.cpu_count++] = apic_id;
            printf("[acpi]   CPU   apic_id=%d %s\n", apic_id,
                   (flags & 1) ? "enabled" : "disabled");
            break;
        }
        case MADT_IOAPIC: {
            uint8_t  id   = p[2];
            uint32_t addr = *(uint32_t *)(p + 4);
            uint32_t gsi  = *(uint32_t *)(p + 8);
            if (info.ioapic_count++ == 0) info.ioapic_addr = addr;
            printf("[acpi]   IOAPIC id=%d at 0x%x  gsi_base=%d\n", id, addr, gsi);
            break;
        }
        case MADT_ISO: {
            uint8_t  irq = p[3];
            uint32_t gsi = *(uint32_t *)(p + 4);
            printf("[acpi]   IRQ%d -> GSI %d\n", irq, gsi);
            break;
        }
        case MADT_LAPIC_OVERRIDE:
            info.lapic_addr = *(uint64_t *)(p + 4);
            break;
        }
        p += e->length;
    }
}


/* ============================================================
 * 키보드·마우스는 ACPI에 어떻게 적혀 있나
 *
 * 1) FADT(서명 "FACP")의 IAPC_BOOT_ARCH 플래그: bit1 = "8042 키보드 컨트롤러 있음".
 *    단, FADT 리비전 2(ACPI 2.0) 이상에서만 정의된 칸이다.
 * 2) DSDT: 메인보드 장치 목록. AML이라는 바이트코드 프로그램이라 원래는 인터프리터가 필요하다.
 *    여기서는 해석하지 않고, 자주 쓰이는 고정 패턴만 바이트로 찾아 읽는다.
 *      Device (KBD_) {                     5B 82 <PkgLength> "KBD_" ...
 *          Name (_HID, EisaId("PNP0303"))  08 "_HID" 0C 41 D0 03 03
 *          Name (_CRS, ResourceTemplate(){ 08 "_CRS" 11 <PkgLength> <크기> <리소스 서술자들>
 *              IO (Decode16, 0x60, 0x60, 1, 1)   47 01 60 00 60 00 01 01
 *              IRQNoFlags () {1}                 22 02 00   (비트마스크: bit1 = IRQ1)
 *          })
 *      }
 *    _CRS가 Method(함수)로 되어 있으면 실행해야 알 수 있어서, 여기서는 읽지 못한다.
 * ============================================================ */

static void print_hex2(uint8_t v) {
    const char *d = "0123456789ABCDEF";
    printf("%c%c", d[v >> 4], d[v & 0xF]);
}

/* 압축된 EISA ID 4바이트 → "PNP0303" 같은 7글자 */
static void print_eisa_id(const uint8_t *b) {
    uint16_t v = (uint16_t)((b[0] << 8) | b[1]);
    printf("%c%c%c", '@' + ((v >> 10) & 0x1F), '@' + ((v >> 5) & 0x1F), '@' + (v & 0x1F));
    print_hex2(b[2]);
    print_hex2(b[3]);
}

static int eisa_is(const uint8_t *b, const char *id7) {
    uint16_t v = (uint16_t)((b[0] << 8) | b[1]);
    const char *d = "0123456789ABCDEF";
    return id7[0] == '@' + ((v >> 10) & 0x1F) && id7[1] == '@' + ((v >> 5) & 0x1F) &&
           id7[2] == '@' + (v & 0x1F) &&
           id7[3] == d[b[2] >> 4] && id7[4] == d[b[2] & 0xF] &&
           id7[5] == d[b[3] >> 4] && id7[6] == d[b[3] & 0xF];
}

/* AML PkgLength: 첫 바이트의 위 2비트 = 뒤따르는 바이트 수. *size에 PkgLength 자신의 바이트 수 */
static uint32_t aml_pkglen(const uint8_t *p, int *size) {
    int extra = p[0] >> 6;
    *size = 1 + extra;
    if (extra == 0) return p[0] & 0x3F;
    uint32_t len = p[0] & 0x0F;
    for (int i = 0; i < extra; i++) len |= (uint32_t)p[1 + i] << (4 + 8 * i);
    return len;
}

/* pos를 감싸는 가장 가까운 Device(...) 를 찾아 이름과 범위를 돌려준다 */
static int find_device(const uint8_t *b, uint32_t len, uint32_t pos,
                       char name[5], uint32_t *dev_end) {
    for (uint32_t k = pos; k-- > 36 && pos - k < 4096; ) {
        if (b[k] != 0x5B || b[k + 1] != 0x82) continue;     /* DeviceOp */
        int sz;
        uint32_t plen = aml_pkglen(b + k + 2, &sz);
        uint32_t end = k + 2 + plen;
        if (end <= pos || end > len) continue;               /* pos를 감싸지 않음 */
        const uint8_t *n = b + k + 2 + sz;
        while (*n == '\\' || *n == '^') n++;                 /* 경로 앞 기호 건너뛰기 */
        if (*n == 0x2E) n += 5;                              /* 두 마디 이름이면 뒤 마디 */
        for (int i = 0; i < 4; i++) name[i] = (char)n[i];
        name[4] = 0;
        *dev_end = end;
        return 1;
    }
    return 0;
}

/* 장치 범위 안의 Name(_CRS, 버퍼)를 찾아 IO 포트와 IRQ를 출력한다 */
static void print_crs(const uint8_t *b, uint32_t start, uint32_t end) {
    for (uint32_t k = start; k + 6 < end; k++) {
        if (b[k] != '_' || b[k + 1] != 'C' || b[k + 2] != 'R' || b[k + 3] != 'S') continue;
        if (b[k - 1] == 0x14) { printf(" (_CRS is a method: needs an AML interpreter)"); return; }
        if (b[k - 1] != 0x08 || b[k + 4] != 0x11) continue;  /* Name(_CRS, Buffer) 꼴만 */
        int sz;
        uint32_t plen = aml_pkglen(b + k + 5, &sz);
        const uint8_t *q   = b + k + 5 + sz;
        const uint8_t *qe  = b + k + 5 + plen;
        if (*q == 0x0A) q += 2; else if (*q == 0x0B) q += 3; /* 버퍼 크기 값 건너뛰기 */
        while (q < qe && *q != 0x79) {                       /* 0x79 = 끝 서술자 */
            uint8_t tag = *q;
            if (tag & 0x80) {                                /* 큰 서술자: 건너뜀 */
                q += 3 + (q[1] | (q[2] << 8));
                continue;
            }
            uint8_t kind = (tag >> 3) & 0x0F, n = tag & 0x07;
            if (kind == 0x08)                                /* IO 포트 */
                printf(" io 0x%x", q[2] | (q[3] << 8));
            else if (kind == 0x04) {                         /* IRQ 비트마스크 */
                uint16_t mask = (uint16_t)(q[1] | (q[2] << 8));
                for (int i = 0; i < 16; i++) if (mask & (1 << i)) printf(" irq %d", i);
            }
            q += 1 + n;
        }
        return;
    }
    printf(" (no _CRS buffer found)");
}

static const char *pnp_name(const uint8_t *id) {
    if (eisa_is(id, "PNP0303")) return "PS/2 keyboard";
    if (eisa_is(id, "PNP0F13")) return "PS/2 mouse";
    if (eisa_is(id, "PNP0501")) return "serial port";
    if (eisa_is(id, "PNP0400")) return "parallel port";
    if (eisa_is(id, "PNP0700")) return "floppy";
    if (eisa_is(id, "PNP0B00")) return "RTC clock";
    if (eisa_is(id, "PNP0103")) return "HPET timer";
    if (eisa_is(id, "PNP0A03")) return "PCI bus";
    if (eisa_is(id, "PNP0A06")) return "resource container";
    if (eisa_is(id, "PNP0C0F")) return "PCI interrupt link";
    if (eisa_is(id, "PNP0A05")) return "generic container";
    return 0;
}

/* DSDT에서 EisaId를 가진 장치를 모두 찾아 출력한다. 키보드·마우스는 포트와 IRQ까지 */
static void scan_dsdt(sdt_header_t *dsdt) {
    const uint8_t *b = (const uint8_t *)dsdt;
    uint32_t len = dsdt->length;
    int kbd = 0, mouse = 0, others = 0;

    printf("[acpi] DSDT at %p, %d bytes of AML. Devices with a PNP ID:\n", (void *)dsdt, len);
    for (uint32_t k = 36; k + 9 < len; k++) {
        /* Name(_HID, EisaId(...)) = 08 "_HID" 0C <4바이트> */
        if (b[k] != 0x08 || b[k + 1] != '_' || b[k + 2] != 'H' || b[k + 3] != 'I' ||
            b[k + 4] != 'D' || b[k + 5] != 0x0C) continue;
        const uint8_t *id = b + k + 6;
        const char *what = pnp_name(id);
        int is_kbd = eisa_is(id, "PNP0303"), is_mouse = eisa_is(id, "PNP0F13");
        if (!is_kbd && !is_mouse) { others++; continue; }    /* 그 밖의 장치는 개수만 */

        char name[5] = "????";
        uint32_t dev_end = k;
        find_device(b, len, k, name, &dev_end);
        printf("[acpi]   %s: ", name);
        print_eisa_id(id);
        printf(" %s", what);
        print_crs(b, k, dev_end);
        printf("\n");
        if (is_kbd) kbd = 1;
        if (is_mouse) mouse = 1;
    }
    printf("[acpi]   (+%d other PNP devices)\n", others);
    printf("[acpi] keyboard: %s, mouse: %s (according to DSDT)\n",
           kbd ? "present" : "not listed", mouse ? "present" : "not listed");
}

static void parse_fadt(sdt_header_t *fadt) {
    const uint8_t *f = (const uint8_t *)fadt;
    uint32_t dsdt = *(const uint32_t *)(f + 40);

    if (fadt->revision >= 2 && fadt->length >= 111) {
        uint16_t boot_arch = *(const uint16_t *)(f + 109);
        printf("[acpi] FADT rev %d: 8042 keyboard controller %s (boot flags 0x%x)\n",
               fadt->revision, (boot_arch & 0x2) ? "present" : "absent", boot_arch);
    } else {
        printf("[acpi] FADT rev %d (ACPI 1.0): 8042 flag not defined until rev 2\n",
               fadt->revision);
    }

    sdt_header_t *d = (sdt_header_t *)(uint64_t)dsdt;
    if (dsdt && dsdt < IDENTITY_LIMIT && sig_eq(d->signature, "DSDT", 4) && checksum_ok(d, d->length))
        scan_dsdt(d);
    else
        printf("[acpi] DSDT at 0x%x not readable\n", dsdt);
}

/* 리눅스 i8042_controller_check와 같은 방식: 출력 버퍼를 비워 보고, 16번 넘게 값이 계속 나오면 없음 */
static void i8042_check(void) {
    int n = 0;
    while (inb(0x64) & 0x01) {
        inb(0x60);
        if (++n > 16) {
            printf("[acpi] 8042 at port 0x64: no controller (buffer never empties)\n");
            return;
        }
    }
    printf("[acpi] 8042 at port 0x64: controller answers (status 0x%x)\n", inb(0x64));
}

void acpi_init(void) {
    rsdp_t *rsdp = find_rsdp();
    if (!rsdp) {
        printf("[acpi] RSDP not found\n");
        return;
    }
    info.found = 1;

    /* ACPI 2.0 이상이고 XSDT가 있으면 64비트 목록을, 아니면 RSDT를 쓴다 */
    int use_xsdt = rsdp->revision >= 2 && rsdp->xsdt_addr &&
                   checksum_ok(rsdp, rsdp->length);
    uint64_t sdt_addr = use_xsdt ? rsdp->xsdt_addr : rsdp->rsdt_addr;

    printf("[acpi] RSDP at %p  revision=%d  %s at 0x%lx\n",
           (void *)rsdp, rsdp->revision, use_xsdt ? "XSDT" : "RSDT", sdt_addr);

    if (sdt_addr >= IDENTITY_LIMIT) {
        printf("[acpi] table is above 1GB (not mapped yet), skipping\n");
        return;
    }

    sdt_header_t *sdt = (sdt_header_t *)sdt_addr;
    if (!checksum_ok(sdt, sdt->length)) {
        printf("[acpi] bad RSDT/XSDT checksum\n");
        return;
    }

    /* 머리 뒤에 다른 표들의 주소가 4바이트(RSDT) 또는 8바이트(XSDT)씩 줄지어 있다 */
    int      entry_size = use_xsdt ? 8 : 4;
    int      n          = (int)((sdt->length - sizeof(sdt_header_t)) / entry_size);
    uint8_t *entries    = (uint8_t *)sdt + sizeof(sdt_header_t);

    printf("[acpi] tables:");
    madt_t *madt = 0;
    sdt_header_t *fadt = 0;
    for (int i = 0; i < n; i++) {
        uint64_t addr = use_xsdt ? *(uint64_t *)(entries + i * 8)
                                 : *(uint32_t *)(entries + i * 4);
        if (addr >= IDENTITY_LIMIT) continue;
        sdt_header_t *t = (sdt_header_t *)addr;
        printf(" ");
        print_sig(t->signature, 4);
        if (sig_eq(t->signature, "APIC", 4) && checksum_ok(t, t->length))
            madt = (madt_t *)t;
        if (sig_eq(t->signature, "FACP", 4) && checksum_ok(t, t->length))
            fadt = t;
    }
    printf("\n");

    if (madt) {
        parse_madt(madt);
        printf("[acpi] %d CPU(s), %d I/O APIC(s)\n", info.cpu_count, info.ioapic_count);
    } else {
        printf("[acpi] MADT not found\n");
    }

    /* 키보드·마우스: ACPI에 물어보고(FADT, DSDT), 컨트롤러에도 직접 확인한다 */
    if (fadt) parse_fadt(fadt);
    else      printf("[acpi] FADT not found\n");
    i8042_check();
}

const acpi_info_t *acpi_get_info(void) {
    return &info;
}
