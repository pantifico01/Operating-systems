/* Программа №1: библиотека подключается на этапе линковки (compile/link time) */
#include <stdio.h>
#include <stdlib.h>
#include "contracts.h"

int main(void) {
    char line[256];
    printf("Команды:\n  1 a b  - количество простых на [a, b]\n  2 x    - перевод x в другую систему\n");

    while (fgets(line, sizeof line, stdin)) {
        int cmd;
        if (sscanf(line, "%d", &cmd) != 1) continue;

        if (cmd == 1) {
            int a, b;
            if (sscanf(line, "%*d %d %d", &a, &b) != 2) {
                printf("Ошибка: ожидается \"1 a b\"\n");
                continue;
            }
            printf("%d\n", prime_count(a, b));
        } else if (cmd == 2) {
            int x;
            if (sscanf(line, "%*d %d", &x) != 1) {
                printf("Ошибка: ожидается \"2 x\"\n");
                continue;
            }
            char *s = convert(x);
            if (s) { printf("%s\n", s); free(s); }
            else printf("Ошибка выделения памяти\n");
        } else {
            printf("Неизвестная команда\n");
        }
    }
    return 0;
}
