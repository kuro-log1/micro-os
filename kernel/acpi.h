#pragma once
#include <stdint.h>

/* ACPI 표에서 읽어 낸 이 컴퓨터의 구성 (지금은 출력만 하고, 멀티코어 단계에서 쓴다) */
typedef struct {
    int      found;          /* RSDP를 찾았나 */
    int      cpu_count;      /* 켜져 있거나 켤 수 있는 CPU 코어 수 */
    uint8_t  apic_ids[64];   /* 코어마다의 Local APIC ID */
    uint64_t lapic_addr;     /* Local APIC 레지스터의 물리 주소 */
    int      ioapic_count;
    uint32_t ioapic_addr;    /* 첫 번째 I/O APIC의 물리 주소 */
} acpi_info_t;

void               acpi_init(void);
const acpi_info_t *acpi_get_info(void);
