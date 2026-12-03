/* Реализация №2: prime_count - решето Эратосфена, convert - троичная система */
#include <stdlib.h>
#include "contracts.h"

int prime_count(int a, int b) {
    if (a > b) { int t = a; a = b; b = t; }
    if (b < 2) return 0;
    if (a < 2) a = 2;

    char *composite = calloc((size_t)b + 1, 1);
    if (!composite) return -1;

    for (long long i = 2; i * i <= b; i++) {
        if (!composite[i]) {
            for (long long j = i * i; j <= b; j += i)
                composite[j] = 1;
        }
    }

    int count = 0;
    for (int i = a; i <= b; i++)
        if (!composite[i]) count++;

    free(composite);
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
    return convert_base(x, 3);
}
