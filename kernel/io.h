/* io.h — I/O 포트로 장치와 1바이트씩 주고받는 함수 */
#pragma once
#include <stdint.h>

/* 포트에 1바이트를 쓴다 */
static inline void outb(uint16_t port, uint8_t value) {
    __asm__ volatile("outb %0, %1" : : "a"(value), "Nd"(port));
}

/* 포트에서 1바이트를 읽는다 */
static inline uint8_t inb(uint16_t port) {
    uint8_t value;
    __asm__ volatile("inb %1, %0" : "=a"(value) : "Nd"(port));
    return value;
}

/* 느린 옛 장치가 따라올 시간을 준다 (1-8의 PIC에서 쓴다) */
static inline void io_wait(void) {
    outb(0x80, 0);
}
