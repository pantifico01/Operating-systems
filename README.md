# Operating-systems
Лаба 1:
файлы: child1.c child2.c parent.c
компиляция
gcc -o parent parent.c
gcc -o child1 child1.c
gcc -o child2 child2.c

запуск 
./parent

условие: Вариант 20) Правило фильтрации: строки длины больше 10 символов отправляются в pipe2, иначе
в pipe1. Дочерние процессы инвертируют строки.
Читает из консоли, пишет в файл

Лаба 2: 
файлы: seq.c par.c
вариант 20 - «Дан массив координат (x, y, z). Необходимо найти три точки, которые образуют треугольник максимальной площади»

запуск: 
cd "/mnt/c/Users/Macherator/Desktop/универ/2_курс/лабы_опер_сист/2_лаба"
gcc -O3 -Wall -o seq seq.c -lm
gcc -O3 -Wall -pthread -o par par.c -lm
запуск последовательной 
./seq points.txt
запуск параллельной на 12 потоках 
./par 12 points.txt

Лаба 3:
файлы parent3.c child3.c
cd "/mnt/c/Users/Macherator/Desktop/универ/2_курс/лабы_опер_сист/3_лаба"
компиляция:
gcc -O3 -Wall -o parent3 parent3.c -pthread -lrt
gcc -O3 -Wall -o child3 child3.c -pthread -lrt
запуск:
./parent3
посмотреть результат:
cat out1.txt
cat out2.txt


Лаба 4:
файлы: cantract.h impl1.c impl2.c program1.c program2.c
cd /mnt/c/Users/Macherator/Desktop/универ/2_курс/лабы_опер_сист/4_лаба/коды
gcc -Wall -Wextra -O2 -fPIC -shared -o libimpl1.so impl1.c
gcc -Wall -Wextra -O2 -fPIC -shared -o libimpl2.so impl2.c
gcc -Wall -Wextra -O2 -o program1 program1.c -L. -limpl1 -Wl,-rpath,'$ORIGIN'
gcc -Wall -Wextra -O2 -o program2 program2.c -ldl
запуск:
./program1
Команды:
  1 a b  - количество простых на [a, b]
  2 x    - перевод x в другую систему
1 1 20
8
./program2
Команды:
  0      - переключить реализацию
  1 a b  - количество простых на [a, b]
  2 x    - перевод x в другую систему
Текущая реализация: №1
2 10
1010
0
Переключено на реализацию №2
2 10
101
