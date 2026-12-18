#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "allocator.h"
#include "list.h"
// chcp 65001

int is_prime(int n) {
    if (n < 2) return 0;
    for (int i = 2; i * i <= n; i++) {
        if (n % i == 0) return 0;
    }
    return 1;
}

void dump_callback(allocator_context ctx, const void* addr, size_t size, allocator_block_state state) {
    intptr_t a = (intptr_t)addr;
    const char* s = (state == ALLOCATOR_BLOCK_STATE_OCCUPIED) ? "OCCUPIED" : "ANCILLARY";
    
    if (a < 0) {
        printf("[%ld|%zu] %s\n", (long)a, size, s);
    } else {
        printf("[%ld|%zu] %s\n", (long)a, size, s);
    }
}

int main(int argc, char* argv[]) {
    if (argc != 4) {
        printf("использование: %s размер first|best|worst файл\n", argv[0]);
        return 1;
    }
    
    size_t arena_size = (size_t)atol(argv[1]);
    
    allocator_fit_mode mode;
    if (strcmp(argv[2], "first") == 0) mode = ALLOCATOR_FIT_MODE_FIRST;
    else if (strcmp(argv[2], "best") == 0) mode = ALLOCATOR_FIT_MODE_BEST;
    else if (strcmp(argv[2], "worst") == 0) mode = ALLOCATOR_FIT_MODE_WORST;
    else { printf("невалидный режим\n"); return 1; }
    
    allocator_context manager = NULL;
    if (allocator_init(NULL, &manager, NULL, NULL, arena_size, mode) != 0) {
        printf("инициализация не удалась\n");
        return 1;
    }
    
    void* str_block = NULL;
    const char* hello = "It works!";
    allocator_malloc(manager, strlen(hello) + 1, &str_block);
    strcpy((char*)str_block, hello);
    printf("строка: %s\n", (char*)str_block);
    
    void* arr_block = NULL;
    allocator_malloc(manager, 25 * sizeof(int), &arr_block);
    int* primes = (int*)arr_block;
    int count = 0, num = 2;
    while (count < 25) {
        if (is_prime(num)) {
            primes[count] = num;
            count++;
        }
        num++;
    }
    printf("первые 5 простых: %d %d %d %d %d\n", primes[0], primes[1], primes[2], primes[3], primes[4]);
    
    List* list = list_create(manager);
    
    FILE* f = fopen(argv[3], "r");
    if (!f) { printf("файл не найден\n"); return 1; }
    
    char line[256];
    while (fgets(line, sizeof(line), f)) {
        line[strcspn(line, "\n")] = 0;
        
        if (strncmp(line, "add ", 4) == 0) {
            Data d;
            char name_buf[32], surname_buf[32];
            if (sscanf(line + 4, "%d %31s %31s %d", &d.id, name_buf, surname_buf, &d.group) == 4) {
                void* nb = NULL, *sb = NULL;
                allocator_malloc(manager, strlen(name_buf) + 1, &nb);
                strcpy((char*)nb, name_buf);
                d.name = (char*)nb;
                
                allocator_malloc(manager, strlen(surname_buf) + 1, &sb);
                strcpy((char*)sb, surname_buf);
                d.surname = (char*)sb;
                
                list_add(list, d);
            }
        } 
        else if (strncmp(line, "remove ", 7) == 0) {
            int id;
            if (sscanf(line + 7, "%d", &id) == 1) {
                list_remove(list, id);
            }
        }
    }
    fclose(f);
    
    list_print(list);
    
    printf("\nMEMORY DUMP\n");
    allocator_dump(manager, dump_callback);
    
    list_destroy(list);
    allocator_free(manager, &str_block);
    allocator_free(manager, &arr_block);
    
    allocator_deinit(&manager);
    
    return 0;
}