/* printf.h — 화면과 시리얼에 서식대로 글을 찍는 함수 */
#pragma once

/* 쓸 수 있는 서식: %c %s %d %u %x %p %%, 그리고 %ld %lu %lx */
void printf(const char *format, ...);
