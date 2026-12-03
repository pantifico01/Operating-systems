/* Реализация №1: prime_count - наивный алгоритм, convert - двоичная система */
#include <stdlib.h>
#include <string.h>
#include "contracts.h"

static int is_prime_naive(int n) {
    if (n < 2) return 0;
    /* проверяем делимость на все предыдущие числа */
    for (int d = 2; d < n; d++) {
        if (n % d == 0) return 0;
    }
    return 1;
}

int prime_count(int a, int b) {
    if (a > b) { int t = a; a = b; b = t; }
    if (a < 1) a = 1;
    int count = 0;
    for (int i = a; i <= b; i++) {
        if (is_prime_naive(i)) count++;
    }
    return count;
}

static char *convert_base(int x, int base) {
    char buf[40];
    int pos = 0;
    int negative = x < 0;
    long long v = negative ? -(long long)x : x;

    if (v == 0) buf[pos++] = '0';
    while (v > 0) {
        buf[pos++] = (char)('0' + v % base);
        v /= base;
    }
    if (negative) buf[pos++] = '-';

    char *res = malloc((size_t)pos + 1);
    if (!res) return NULL;
    for (int i = 0; i < pos; i++) res[i] = buf[pos - 1 - i];
    res[pos] = '\0';
    return res;
}

char *convert(int x) {
    return convert_base(x, 2);
}
