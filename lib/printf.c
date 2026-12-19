/* printf.c — 서식 문자열을 읽어 값을 글자로 바꿔 찍는다 */
#include "lib/printf.h"
#include "drivers/vga.h"
#include "drivers/serial.h"
#include <stdarg.h>
#include <stdint.h>

#define DECIMAL        10
#define HEXADECIMAL    16
#define NO_PADDING     0
#define POINTER_DIGITS 16   /* 64비트 주소는 16진수 16자리 */
#define MAX_DIGITS     64   /* 64비트 숫자를 2진수로 적어도 64자리 */

static void put_char(char c) {
    vga_putchar(c);
    serial_putchar(c);
}

static void put_string(const char *text) {
    for (int i = 0; text[i]; i++)
        put_char(text[i]);
}

/* 숫자를 base 진법의 글자로 바꿔 찍는다. min_digits보다 짧으면 앞을 0으로 채운다 */
static void put_number(uint64_t number, int base, int min_digits) {
    char digits[MAX_DIGITS];
    int count = 0;

    /* 끝자리부터 하나씩 떼어 담는다 */
    do {
        digits[count++] = "0123456789abcdef"[number % base];
        number /= base;
    } while (number > 0);

    while (count < min_digits)
        digits[count++] = '0';

    /* 거꾸로 담겼으니 뒤에서부터 찍는다 */
    while (count > 0)
        put_char(digits[--count]);
}

static void put_signed(int64_t number) {
    uint64_t size = (uint64_t)number;
    if (number < 0) {
        put_char('-');
        size = 0 - size;
    }
    put_number(size, DECIMAL, NO_PADDING);
}

void printf(const char *format, ...) {
    va_list args;
    va_start(args, format);

    for (int i = 0; format[i]; i++) {
        if (format[i] != '%') {
            put_char(format[i]);
            continue;
        }
        i++;                            /* '%' 다음 글자로 */

        int is_long = 0;
        if (format[i] == 'l') {
            is_long = 1;
            i++;
        }
        if (format[i] == '\0')          /* 서식이 '%'로 끝남 */
            break;

        switch (format[i]) {
        case 'c':
            put_char((char)va_arg(args, int));
            break;
        case 's':
            put_string(va_arg(args, const char *));
            break;
        case 'd':
            put_signed(is_long ? va_arg(args, long) : va_arg(args, int));
            break;
        case 'u':
            put_number(is_long ? va_arg(args, unsigned long)
                               : va_arg(args, unsigned int),
                       DECIMAL, NO_PADDING);
            break;
        case 'x':
            put_number(is_long ? va_arg(args, unsigned long)
                               : va_arg(args, unsigned int),
                       HEXADECIMAL, NO_PADDING);
            break;
        case 'p':
            put_string("0x");
            put_number((uint64_t)va_arg(args, void *),
                       HEXADECIMAL, POINTER_DIGITS);
            break;
        case '%':
            put_char('%');
            break;
        default:                        /* 모르는 서식은 그대로 찍는다 */
            put_char('%');
            put_char(format[i]);
            break;
        }
    }

    va_end(args);
}
