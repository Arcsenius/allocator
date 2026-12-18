#ifndef LIST_H
#define LIST_H

#include "allocator.h"
#include <stddef.h>

typedef struct {
    int id;
    char* name;
    char* surname;
    int group;
} Data;

// узел однонаправленного списка
typedef struct ListNode {
    Data data;
    struct ListNode* next;
} ListNode;

typedef struct {
    ListNode* head;
    allocator_context allocator;
} List;

List* list_create(allocator_context alloc);
void list_destroy(List* list);
int list_add(List* list, Data new_data);
int list_remove(List* list, int id_to_remove);
void list_print(const List* list);

#endif