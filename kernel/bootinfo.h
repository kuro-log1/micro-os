#pragma once
#include <stdint.h>

/* GRUB이 eax/ebx로 넘겨준 multiboot2 부팅 정보를 훑어서 출력한다 (읽기만 함)
 *   _firmware: 펌웨어(BIOS)에게서 온 정보 — 메모리 지도, 부팅 장치, 화면, ACPI 위치
 *   _kernel  : GRUB과 커널에 대한 정보 — 부트로더 이름, 커널이 올라간 주소와 섹션 */
void bootinfo_print_firmware(uint64_t magic, uint64_t info);
void bootinfo_print_kernel(uint64_t magic, uint64_t info);

/* 키를 누를 때까지 멈춘다. 인터럽트 없이 키보드 컨트롤러를 직접 확인(폴링)한다 */
void bootinfo_wait_key(void);

/* 키를 기다린 뒤 화면을 지워 다음 페이지로 넘어간다 */
void bootinfo_next_page(void);
