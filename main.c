#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <ctype.h>
#include <errno.h>
#include <inttypes.h>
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
    (void)ctx;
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
    
    char* end = NULL;
    errno = 0;
    uintmax_t parsed_size = strtoumax(argv[1], &end, 10);
    if (argv[1][0] == '-' || end == argv[1] || *end != '\0' ||
        errno == ERANGE || parsed_size == 0 || parsed_size > SIZE_MAX) {
        fprintf(stderr, "невалидный размер арены\n");
        return 1;
    }
    size_t arena_size = (size_t)parsed_size;
    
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
    
    int status = 1;
    FILE* f = NULL;
    List* list = NULL;
    void* arr_block = NULL;
    void* str_block = NULL;
    const char* hello = "It works!";
    if (allocator_malloc(manager, strlen(hello) + 1, &str_block) != 0) goto out_of_memory;
    strcpy((char*)str_block, hello);
    printf("строка: %s\n", (char*)str_block);
    
    if (allocator_malloc(manager, 25 * sizeof(int), &arr_block) != 0) goto out_of_memory;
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
    
    list = list_create(manager);
    if (list == NULL) goto out_of_memory;
    
    f = fopen(argv[3], "r");
    if (!f) { perror(argv[3]); goto cleanup; }
    
    char line[256];
    while (fgets(line, sizeof(line), f)) {
        line[strcspn(line, "\n")] = 0;
        
        char* command = line;
        while (isspace((unsigned char)*command)) command++;
        if (strncmp(command, "add ", 4) == 0) {
            Data d;
            char name_buf[32], surname_buf[32];
            if (sscanf(command + 4, "%d %31s %31s %d", &d.id, name_buf, surname_buf, &d.group) == 4) {
                void* nb = NULL, *sb = NULL;
                if (allocator_malloc(manager, strlen(name_buf) + 1, &nb) != 0) goto out_of_memory;
                strcpy((char*)nb, name_buf);
                d.name = (char*)nb;
                
                if (allocator_malloc(manager, strlen(surname_buf) + 1, &sb) != 0) {
                    allocator_free(manager, &nb);
                    goto out_of_memory;
                }
                strcpy((char*)sb, surname_buf);
                d.surname = (char*)sb;
                
                if (list_add(list, d) != 0) {
                    allocator_free(manager, &nb);
                    allocator_free(manager, &sb);
                    goto out_of_memory;
                }
            }
        } 
        else if (strncmp(command, "remove ", 7) == 0) {
            int id;
            if (sscanf(command + 7, "%d", &id) == 1) {
                list_remove(list, id);
            }
        }
    }
    if (ferror(f)) { perror(argv[3]); goto cleanup; }
    fclose(f);
    f = NULL;
    
    list_print(list);
    
    printf("\nMEMORY DUMP\n");
    allocator_dump(manager, dump_callback);
    
    status = 0;
    goto cleanup;

out_of_memory:
    fprintf(stderr, "недостаточно памяти в арене\n");
cleanup:
    if (f != NULL) fclose(f);
    list_destroy(list);
    allocator_free(manager, &str_block);
    allocator_free(manager, &arr_block);
    
    allocator_deinit(&manager);
    
    return status;
}