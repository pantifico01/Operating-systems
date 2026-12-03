#ifndef CONTRACTS_H
#define CONTRACTS_H

/* Контракт 3: количество простых чисел на отрезке [a, b] (a, b - натуральные) */
int prime_count(int a, int b);

/* Контракт 8: перевод числа x из десятичной системы в другую.
   Возвращает строку, выделенную через malloc (вызывающий обязан сделать free). */
char *convert(int x);

#endif
