#include "list.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>


List* list_create(allocator_context alloc) {
    if (alloc == NULL) return NULL;
    
    List* list = NULL;
    if (allocator_malloc(alloc, sizeof(List), (allocator_block*)&list) != 0) {
        return NULL;
    }
    
    list->head = NULL;
    list->allocator = alloc;
    return list;
}

void list_destroy(List* list) {
    if (list == NULL) return;
    
    ListNode* current = list->head;
    while (current != NULL) {
        ListNode* next = current->next;
        
        if (current->data.name != NULL) {
            allocator_free(list->allocator, (allocator_block*)&current->data.name);
        }
        if (current->data.surname != NULL) {
            allocator_free(list->allocator, (allocator_block*)&current->data.surname);
        }
        
        allocator_free(list->allocator, (allocator_block*)&current);
        current = next;
    }
    
    allocator_free(list->allocator, (allocator_block*)&list);
}

int list_add(List* list, Data new_data) {
    if (list == NULL) return -1;
    
    allocator_block block = NULL;
    if (allocator_malloc(list->allocator, sizeof(ListNode), &block) != 0) {
        return -1;
    }
    ListNode* new_node = block;
    
    new_node->data = new_data;
    new_node->next = NULL;
    
    if (list->head == NULL) {
        list->head = new_node;
        return 0;
    }
    
    ListNode* prev = NULL;
    ListNode* curr = list->head;
    
    while (curr != NULL) {

        if (new_data.group < curr->data.group) {
            break;
        }

        if (new_data.group == curr->data.group && strcmp(new_data.surname, curr->data.surname) < 0) {
            break;
        }
        prev = curr;
        curr = curr->next;
    }
    

    new_node->next = curr;
    if (prev == NULL) {
        list->head = new_node;
    } else {
        prev->next = new_node;
    }
    
    return 0;
}

int list_remove(List* list, int id_to_remove) {
    if (list == NULL) return -1;
    
    ListNode* curr = list->head;
    ListNode* prev = NULL;
    int removed_count = 0;
    
    while (curr != NULL) {
        if (curr->data.id == id_to_remove) {

            ListNode* to_delete = curr;
            
            if (prev == NULL) {
                list->head = curr->next;
            } else {
                prev->next = curr->next;
            }
            
            curr = curr->next;
            

            if (to_delete->data.name != NULL) {
                allocator_free(list->allocator, (allocator_block*)&to_delete->data.name);
            }
            if (to_delete->data.surname != NULL) {
                allocator_free(list->allocator, (allocator_block*)&to_delete->data.surname);
            }
            allocator_free(list->allocator, (allocator_block*)&to_delete);
            
            removed_count++;
        } else {
            prev = curr;
            curr = curr->next;
        }
    }
    
    return removed_count > 0 ? 0 : -1;
}


void list_print(const List* list) {
    if (list == NULL || list->head == NULL) {
        printf("список пуст\n");
        return;
    }
    
    printf("\tсодержимое списка\n");
    ListNode* curr = list->head;
    while (curr != NULL) {
        printf("ID: %d, Group: %d, Name: %s, Surname: %s\n", 
               curr->data.id, curr->data.group, curr->data.name, curr->data.surname);
        curr = curr->next;
    }
    printf("-------------------------\n");
}