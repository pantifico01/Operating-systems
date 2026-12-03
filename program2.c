/* Программа №2: библиотеки загружаются во время исполнения через dlopen/dlsym */
#include <stdio.h>
#include <stdlib.h>
#include <dlfcn.h>

typedef int   (*prime_count_t)(int, int);
typedef char *(*convert_t)(int);

static const char *LIB_PATHS[2] = { "./libimpl1.so", "./libimpl2.so" };

static void *handle = NULL;
static prime_count_t prime_count_fn = NULL;
static convert_t convert_fn = NULL;

static int load_lib(int idx) {
    void *h = dlopen(LIB_PATHS[idx], RTLD_LAZY);
    if (!h) {
        fprintf(stderr, "dlopen(%s): %s\n", LIB_PATHS[idx], dlerror());
        return -1;
    }
    dlerror();
    prime_count_t pc = (prime_count_t)dlsym(h, "prime_count");
    convert_t cv = (convert_t)dlsym(h, "convert");
    if (!pc || !cv) {
        fprintf(stderr, "dlsym: %s\n", dlerror() ? dlerror() : "функция не найдена");
        dlclose(h);
        return -1;
    }
    if (handle) dlclose(handle);
    handle = h;
    prime_count_fn = pc;
    convert_fn = cv;
    return 0;
}

int main(void) {
    int current = 0;
    if (load_lib(current) != 0) return 1;

    printf("Команды:\n  0      - переключить реализацию\n  1 a b  - количество простых на [a, b]\n  2 x    - перевод x в другую систему\n");
    printf("Текущая реализация: №%d\n", current + 1);

    char line[256];
    while (fgets(line, sizeof line, stdin)) {
        int cmd;
        if (sscanf(line, "%d", &cmd) != 1) continue;

        if (cmd == 0) {
            int next = 1 - current;
            if (load_lib(next) == 0) {
                current = next;
                printf("Переключено на реализацию №%d\n", current + 1);
            }
        } else if (cmd == 1) {
            int a, b;
            if (sscanf(line, "%*d %d %d", &a, &b) != 2) {
                printf("Ошибка: ожидается \"1 a b\"\n");
                continue;
            }
            printf("%d\n", prime_count_fn(a, b));
        } else if (cmd == 2) {
            int x;
            if (sscanf(line, "%*d %d", &x) != 1) {
                printf("Ошибка: ожидается \"2 x\"\n");
                continue;
            }
            char *s = convert_fn(x);
            if (s) { printf("%s\n", s); free(s); }
            else printf("Ошибка выделения памяти\n");
        } else {
            printf("Неизвестная команда\n");
        }
    }

    if (handle) dlclose(handle);
    return 0;
}
