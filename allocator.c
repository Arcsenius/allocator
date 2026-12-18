#include <stddef.h>
#include <stdlib.h>
#include <stdint.h>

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

    if (to_init == NULL || available_space_size == 0 || !valid_fit(initial_fit_mode) ||
        (init_context != NULL && (allocate == NULL || deallocate == NULL))) return -1;

    size_t root_span = 1;
    while (root_span < available_space_size) {
        if (root_span > SIZE_MAX / 2) return -1;
        root_span *= 2;
    }
    if (root_span > (SIZE_MAX - sizeof(Allocator)) / 3) return -1;
    size_t tree_size = root_span * 2;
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

Buddy find_best_free(const Allocator* a, Buddy b, size_t size){
    if (size == 0 || b.span < size)
        return NULL_BUDDY;

    if(a->tree[b.index] == BUDDY_FREE)
        return b;

    if(a->tree[b.index] != BUDDY_SPLIT)
        return NULL_BUDDY;

    Buddy left = find_best_free(a, left_child(b), size);
    Buddy right = find_best_free(a, right_child(b), size);

    if(left.index == 0)
        return right;

    if(right.index == 0)
        return left;

    return left.span <= right.span ? left : right;
}

Buddy find_worst_free(const Allocator* a, Buddy b, size_t size){
    if (size == 0 || b.span < size)
        return NULL_BUDDY;

    if(a->tree[b.index] == BUDDY_FREE)
        return b;

    if(a->tree[b.index] != BUDDY_SPLIT)
        return NULL_BUDDY;

    Buddy left = find_worst_free(a, left_child(b), size);
    Buddy right = find_worst_free(a, right_child(b), size);

    if(left.index == 0)
        return right;

    if(right.index == 0)
        return left;

    return left.span >= right.span ? left : right;
}

int allocator_malloc(allocator_context context, size_t block_size, allocator_block* result_target){

    if(context == NULL || result_target == NULL || block_size == 0) return -1;

    Allocator* a = (Allocator*)context;
    Buddy root = {1, 0, a->root_span};

    Buddy found;

    switch(a->fit_mod){
        case ALLOCATOR_FIT_MODE_FIRST: 
            found = find_first_free(a, root, block_size);
            break;
        case ALLOCATOR_FIT_MODE_BEST:
            found = find_best_free(a, root, block_size);
            break;
        case ALLOCATOR_FIT_MODE_WORST:
            found = find_worst_free(a, root, block_size);
            break;
        default:
            return -1;
    }

    if(found.index == 0) return -1;

    Buddy current = found;

    while(current.span/2 >= block_size){

        a->tree[current.index] = BUDDY_SPLIT;

        Buddy right = right_child(current);
        a->tree[right.index] = BUDDY_FREE;

        current = left_child(current);
        a->tree[current.index] = BUDDY_FREE;
    }

    a->tree[current.index] = BUDDY_OCCUPIED;
    *result_target = (allocator_block)(a->arena + current.offset);

    return 0;
}


int release_buddy(Allocator* a, Buddy b, const void* address){
    if(a->tree[b.index] == BUDDY_OCCUPIED){
        
        if(address != a->arena + b.offset)
            return -1;

        a->tree[b.index] = BUDDY_FREE;
        return 0;
    }

    if(a->tree[b.index] != BUDDY_SPLIT)
        return -1;
    
    Buddy left = left_child(b);
    Buddy right = right_child(b);

    if(release_buddy(a, left, address) != 0 && release_buddy(a, right, address) != 0){
        return -1;
    }

    if(a->tree[left.index] == BUDDY_FREE && a->tree[right.index] == BUDDY_FREE)
        a->tree[b.index] = BUDDY_FREE;

    return 0;
}

int allocator_free(allocator_context context, allocator_block *to_deallocate){

    if(context == NULL || to_deallocate == NULL || *to_deallocate == NULL)
        return -1;

    Allocator* a = context;
    Buddy root = {1,0,a->root_span};

    if(release_buddy(a, root, *to_deallocate) != 0){
        to_deallocate = 0;
        return -1;
    }

    *to_deallocate = NULL;
    return 0;
}


int allocator_deinit(allocator_context *to_deinit){
    if(to_deinit == NULL || *to_deinit == NULL)
        return -1;

    Allocator* a = (Allocator*)(*to_deinit);
    allocator_context parent = a->parent;
    deallocate_implementation deallocate = a->deallocate;

    if(parent != NULL && deallocate == NULL)
        return -1;

    if(parent == NULL){
        free(a);
    } else {
        deallocate(parent, a);
    }

    *to_deinit = NULL;
    return 0;
}

void dump_buddy(const Allocator* a, Buddy b, 
    void (*call_back)(allocator_context, const void*, size_t, allocator_block_state)){

    if(a->tree[b.index] == BUDDY_OCCUPIED){
        
        call_back((allocator_context)a, (const void*)(a->arena + b.offset), (size_t)b.span, ALLOCATOR_BLOCK_STATE_OCCUPIED);
    
    } else if(a->tree[b.index] == BUDDY_SPLIT){
        
        dump_buddy(a, left_child(b), call_back);
        dump_buddy(a, right_child(b), call_back);
    }
}


int allocator_dump(allocator_context const custom_manager,
    void (*block_dump_callback)(allocator_context const custom_manager,
    void const *block_local_address_shift, size_t block_size,
    allocator_block_state block_state)){

    if(custom_manager == NULL || block_dump_callback == NULL)
        return -1;

    const Allocator* a = custom_manager;
    size_t metadata_size = (size_t)(a->arena - (const unsigned char*)a);

    block_dump_callback(custom_manager, (const void*)(-(uintptr_t)metadata_size), metadata_size, ALLOCATOR_BLOCK_STATE_ANCILLARY);
    Buddy root = {1, 0, a->root_span};

    dump_buddy(a, root, block_dump_callback);
    return 0;
}

int allocator_set_fit_mode(allocator_context target, allocator_fit_mode to_set){
    if(target == NULL || !valid_fit(to_set)) return -1;

    Allocator* a = target;
    a->fit_mod = to_set;
    return 0;
}

void* allocator_allocate_adapter(void* context, size_t block_size){
    allocator_block block = NULL;
    if (allocator_malloc(context, block_size, &block) != 0) return NULL;
    return block;
}


void allocator_deallocate_adapter(void* context, void* to_deallocate){
    // Callback не возвращает статус; проверку адреса выполняет allocator_free
    allocator_block block = to_deallocate;
    (void)allocator_free(context, &block);
}