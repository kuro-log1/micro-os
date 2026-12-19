/* main.c — 1-3: 64비트로 도는 첫 C 코드. 화면 둘째 줄에 글을 쓴다 */

#include <stdint.h>

#define MULTIBOOT2_BOOT_MAGIC 0x36D76289   /* GRUB이 eax로 넘겨준 확인 값 */
#define VGA_TEXT_BUFFER       0xB8000
#define SCREEN_COLUMNS        80           /* 화면 한 줄의 칸 수 */
#define WHITE_ON_BLACK        0x0F

void kernel_main(uint64_t magic, uint64_t boot_info) {
    (void)boot_info;                       /* 1-6에서 쓴다 */

    volatile uint16_t *second_line = (uint16_t *)VGA_TEXT_BUFFER + SCREEN_COLUMNS;

    const char *message = (magic == MULTIBOOT2_BOOT_MAGIC)
        ? "Hello from 64-bit C! (magic OK)"
        : "Hello from 64-bit C! (bad magic)";

    for (int i = 0; message[i]; i++)
        second_line[i] = (WHITE_ON_BLACK << 8) | message[i];

    for (;;) __asm__ volatile("hlt");
}
