/* vga.c — 화면 드라이버: 다음에 쓸 자리를 기억하며 글자를 화면 메모리에 쓴다 */

#include "drivers/vga.h"

#define SCREEN_WIDTH   80
#define SCREEN_HEIGHT  25
#define WHITE_ON_BLACK 0x0F

static volatile uint16_t *const screen = (uint16_t *)0xB8000;

/* 다음 글자를 쓸 자리 */
static int cursor_row    = 0;
static int cursor_column = 0;

/* 화면 한 칸 = [색][글자] 2바이트 */
static uint16_t make_cell(char c, uint8_t color) {
    return ((uint16_t)color << 8) | (uint8_t)c;
}

static int cell_index(int row, int column) {
    return row * SCREEN_WIDTH + column;
}

/* 모든 줄을 한 줄 위로 올리고 맨 아랫줄을 비운다 */
static void scroll(void) {
    for (int row = 0; row < SCREEN_HEIGHT - 1; row++)
        for (int column = 0; column < SCREEN_WIDTH; column++)
            screen[cell_index(row, column)] = screen[cell_index(row + 1, column)];

    for (int column = 0; column < SCREEN_WIDTH; column++)
        screen[cell_index(SCREEN_HEIGHT - 1, column)] = make_cell(' ', WHITE_ON_BLACK);
}

void vga_clear(void) {
    for (int i = 0; i < SCREEN_WIDTH * SCREEN_HEIGHT; i++)
        screen[i] = make_cell(' ', WHITE_ON_BLACK);
    cursor_row    = 0;
    cursor_column = 0;
}

void vga_init(void) {
    vga_clear();
}

/* 한 칸 뒤로 가서 그 글자를 지운다 */
static void backspace(void) {
    if (cursor_column > 0) {
        cursor_column--;
    } else if (cursor_row > 0) {
        cursor_row--;
        cursor_column = SCREEN_WIDTH - 1;
    }
    screen[cell_index(cursor_row, cursor_column)] = make_cell(' ', WHITE_ON_BLACK);
}

void vga_putchar(char c) {
    if (c == '\n') {
        cursor_column = 0;
        cursor_row++;
    } else if (c == '\r') {
        cursor_column = 0;
    } else if (c == '\b') {
        backspace();
    } else {
        screen[cell_index(cursor_row, cursor_column)] = make_cell(c, WHITE_ON_BLACK);
        cursor_column++;
    }

    if (cursor_column >= SCREEN_WIDTH) {      /* 줄 끝을 넘으면 다음 줄로 */
        cursor_column = 0;
        cursor_row++;
    }
    if (cursor_row >= SCREEN_HEIGHT) {        /* 화면 끝을 넘으면 한 줄 올린다 */
        scroll();
        cursor_row = SCREEN_HEIGHT - 1;
    }
}

uint8_t vga_get_color_at(int column, int row) {
    return screen[cell_index(row, column)] >> 8;
}

void vga_set_color_at(int column, int row, uint8_t color) {
    char c = screen[cell_index(row, column)] & 0x00FF;
    screen[cell_index(row, column)] = make_cell(c, color);
}
