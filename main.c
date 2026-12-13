#include <stddef.h>
#include <stdlib.h>

#define NULL_BUDDY ((Buddy){0, 0, 0})

typedef enum allocator_fit_mode
{
    ALLOCATOR_FIT_MODE_FIRST,
    ALLOCATOR_FIT_MODE_BEST,
    ALLOCATOR_FIT_MODE_WORST
} allocator_fit_mode;


typedef void *(*allocate_implementation)(void *buffer, size_t block_size);
typedef void (*deallocate_implementation)(void *buffer, void *to_deallocate);

typedef enum allocator_block_state
{
    ALLOCATOR_BLOCK_STATE_ANCILLARY,
    ALLOCATOR_BLOCK_STATE_OCCUPIED
} allocator_block_state;


typedef void *allocator_context;
typedef void *allocator_block;

int allocator_init(allocator_context init_context, allocator_context *to_init, 
    allocate_implementation allocate, deallocate_implementation deallocate,
    size_t available_space_size, allocator_fit_mode initial_fit_mode);

int allocator_deinit(allocator_context *to_deinit);

int allocator_malloc(allocator_context context, size_t block_size,
    allocator_block *result_target);

int allocator_free(allocator_context context, allocator_block *to_deallocate);

int allocator_dump(allocator_context const custom_manager,
    void (*block_dump_callback)(allocator_context const custom_manager,
    void const *block_local_address_shift, size_t block_size,
    allocator_block_state block_state));


int allocator_set_fit_mode(allocator_context target, allocator_fit_mode to_set);

typedef enum buddy_state {
    BUDDY_ABSENT,
    BUDDY_FREE,
    BUDDY_SPLIT,
    BUDDY_OCCUPIED
} buddy_state;


/*Структура аллокатора, которая вмещает в себя сразу же необходимую информацию о работе и необходиымые функции*/
typedef struct {

    allocator_context parent;
    allocate_implementation allocate;
    deallocate_implementation deallocate;
    allocator_fit_mode fit_mod;
    size_t arena_size;
    size_t root_span;
    unsigned char* arena;
    unsigned char tree[];
} Allocator;


typedef struct{
    size_t index;
    size_t offset;
    size_t span;
} Buddy;

typedef struct {
    int id;
    char* name;
    char* surname;
    int group;
} Data;


Buddy left_child(Buddy b){
    return (Buddy) {b.index * 2, b.offset, b.span / 2};
}


Buddy right_child(Buddy b){
    return (Buddy) { b.index * 2 + 1, b.offset + b.span / 2, b.span / 2 };
}

int valid_fit(allocator_fit_mode mode){
    return mode == ALLOCATOR_FIT_MODE_BEST ||
        mode == ALLOCATOR_FIT_MODE_FIRST ||
        mode == ALLOCATOR_FIT_MODE_WORST;
}



/** 
 * @brief Считает, сколько байт блока действительно попадает в арену
 * 
 * @param a менеджер, в котором хранится размер арены
 * @param b блок с логическим размером и смещением от начала арены
 * @return Число доступных байт блока
*/
size_t block_capasity(const Allocator* a, Buddy b){

    if (b.offset >= a->arena_size)
        return 0;

    size_t available = a->arena_size - b.offset;

    return b.span < available ? b.span : available;
}

/** 
 * @brief Записывает начальные состояния дерева. Делит блоки, пересекающие правую границу арены, до минимального размера
 * @param a инициализируемый мессенджер с массивом состояний
 * @param b вершина, с которой начинается обрвботка этой ветке
*/
void init_tree(Allocator* a, Buddy b){

    size_t capacity = block_capasity(a, b);
    if (capacity == 0){
        a->tree[b.index] = BUDDY_ABSENT;
    } else if (capacity == b.span){
        a->tree[b.index] = BUDDY_FREE;
    } else {
        a->tree[b.index] = BUDDY_SPLIT;
        init_tree(a, left_child(b));
        init_tree(a, right_child(b));
    }
}


int allocator_init(allocator_context init_context, allocator_context *to_init, 
    allocate_implementation allocate, deallocate_implementation deallocate,
    size_t available_space_size, allocator_fit_mode initial_fit_mode){

    if (to_init == NULL) return -1;

    size_t N = 0;

    while (((size_t)1 << N) < available_space_size){
        N++;
    }

    size_t root_span = (size_t)1 << N;
    size_t tree_size = (size_t)1 << (N + 1);

    size_t total_size = sizeof(Allocator) + tree_size + root_span;

    void* raw_memory = NULL;
    
    if (init_context == NULL){
        raw_memory = malloc(total_size);
    } else {
        raw_memory = allocate(init_context, total_size);
    }

    if (!raw_memory) return -1;

    Allocator* a = (Allocator*)raw_memory;

    a->parent = init_context;
    a->allocate = allocate;
    a->deallocate = deallocate;
    a->fit_mod = initial_fit_mode;
    a->arena_size = available_space_size;
    a->root_span = root_span;
    a->arena = (unsigned char*)a + sizeof(Allocator) + tree_size;

    Buddy root = {1, 0, root_span};
    init_tree(a, root);

    *to_init = (allocator_context)a;
    return 0;
}


Buddy find_first_free(const Allocator* a, Buddy b, size_t size){
    if (a->tree[b.index] == BUDDY_ABSENT || a->tree[b.index] == BUDDY_OCCUPIED) 
        return NULL_BUDDY;

    if (a->tree[b.index] == BUDDY_FREE && b.span >= size) 
        return b;

    if (a->tree[b.index] == BUDDY_SPLIT) {
        
        Buddy left = find_first_free(a, left_child(b), size);
        
        if (left.index != 0) return left;

        return find_first_free(a, right_child(b), size);
        
    }
    return NULL_BUDDY;
}


int allocator_malloc(allocator_context context, size_t block_size, allocator_block* result_target){

    if(context == NULL || result_target == NULL) return -1;

    Allocator* a = (Allocator*)context;
    Buddy root = {1, 0, a->root_span};

    Buddy found = find_first_free(a, root, block_size);
    if (found.index == 0) return -1;

    Buddy current = found;
    while (current.span / 2 >= block_size){
        a->tree[current.index] = BUDDY_SPLIT;

        Buddy right = right_child(current);
        a->tree[current.index] = BUDDY_FREE;

        current = left_child(current);
    }

    a->tree[current.index] = BUDDY_OCCUPIED;
    *result_target = (allocator_block)(a->arena + current.offset);
    return 0;

}