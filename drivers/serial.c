/* serial.c — 시리얼 드라이버: 글자를 시리얼 포트 COM1로 한 바이트씩 보낸다 */

#include "drivers/serial.h"
#include "kernel/io.h"

/* COM1이 쓰는 포트 번호들 */
#define COM1                0x3F8
#define DATA_PORT           (COM1 + 0)   /* 보낼 글자를 쓰는 곳 */
#define INTERRUPT_PORT      (COM1 + 1)
#define FIFO_PORT           (COM1 + 2)
#define LINE_CONTROL_PORT   (COM1 + 3)   /* 글자 하나를 어떤 모양으로 보낼지 */
#define MODEM_CONTROL_PORT  (COM1 + 4)
#define LINE_STATUS_PORT    (COM1 + 5)   /* 지금 보낼 수 있는지 알려 주는 곳 */

/* 속도를 정할 때만 앞의 두 포트가 나눗수 자리로 바뀐다 */
#define DIVISOR_LOW_PORT    (COM1 + 0)
#define DIVISOR_HIGH_PORT   (COM1 + 1)
#define DIVISOR_MODE        0x80         /* 7번 비트: 나눗수 자리를 연다 */
#define DIVISOR_115200      1            /* 115200 ÷ 1 = 초당 115200비트 */

#define NO_INTERRUPTS       0x00
#define EIGHT_BITS_ONE_STOP 0x03         /* 글자 8비트, 확인 비트 없음, 끝 표시 1비트 */
#define FIFO_ENABLE         0xC7         /* 대기 줄을 비우고 켠다 */
#define MODEM_READY         0x0B         /* 보낼 준비가 됐다고 알린다 */
#define TRANSMIT_EMPTY      0x20         /* 5번 비트: 다음 글자를 받을 수 있다 */

void serial_init(void) {
    outb(INTERRUPT_PORT, NO_INTERRUPTS);

    outb(LINE_CONTROL_PORT, DIVISOR_MODE);
    outb(DIVISOR_LOW_PORT, DIVISOR_115200);
    outb(DIVISOR_HIGH_PORT, 0);

    outb(LINE_CONTROL_PORT, EIGHT_BITS_ONE_STOP);
    outb(FIFO_PORT, FIFO_ENABLE);
    outb(MODEM_CONTROL_PORT, MODEM_READY);
}

static int can_send(void) {
    return inb(LINE_STATUS_PORT) & TRANSMIT_EMPTY;
}

void serial_putchar(char c) {
    while (!can_send())
        ;                                /* 보낼 수 있을 때까지 기다린다 */
    outb(DATA_PORT, (uint8_t)c);
}
