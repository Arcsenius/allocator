#include <stddef.h>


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

enum buddy_state {
    BUDDY_ABSENT,
    BUDDY_FREE,
    BUDDY_SPLIT,
    BUDDY_OCCUPIED
};


/*Структура аллокатора, которая вмещает в себя сразу же необходимую информацию о работе и необходиымые функции*/
typedef struct {

    allocator_context parent;
    allocate_implementation allocate;
    deallocate_implementation deallicate;
    allocator_fit_mode;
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
        a->tree[b.index] == BUDDY_FREE;
    } else {
        a->tree[b.index] = BUDDY_SPLIT;
        init_tree(a, left_child(b));
        init_tree(a, right_child(b));
    }
}








