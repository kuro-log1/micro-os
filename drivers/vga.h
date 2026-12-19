/* vga.h — 화면 드라이버가 다른 파일에 내놓는 함수 목록 */
#pragma once
#include <stdint.h>

void    vga_init(void);
void    vga_putchar(char c);
void    vga_clear(void);
uint8_t vga_get_color_at(int column, int row);
void    vga_set_color_at(int column, int row, uint8_t color);
