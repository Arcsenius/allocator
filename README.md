## Сборка и запуск

```sh
make
./allocator 4096 first test.txt
```

Нужен C11-компилятор и make. Без make:

```sh
cc -std=c11 -Wall -Wextra main.c allocator.c list.c -o allocator
```

Аргументы: положительный размер арены в байтах, режим `first`, `best` или `worst`, путь к файлу команд. При нехватке памяти программа выводит ошибку и завершается с кодом 1.

Команды файла: `add ID NAME SURNAME GROUP` и `remove ID`. Начальные пробелы допускаются.
