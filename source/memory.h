
/*
 *   Header [memory.h]
 */

#ifndef MEMORY_HEADER_GUARD
#define MEMORY_HEADER_GUARD

#include <stddef.h>
#include <stdint.h>

#define MEMORY_CREATE(type, count) ((type*)MEMORY_Cleared(count, sizeof(type)))

#define MEMORY_RESERVE(list) ((list)->array = (typeof((list)->array))MEMORY_Reserved( \
	(list)->array, (list)->count, &(list)->capacity, sizeof(*(list)->array)))

#define MEMORY_PUSH(list, ...) (MEMORY_RESERVE(list), (list)->array[(list)->count++] = (__VA_ARGS__))

[[nodiscard]] void* MEMORY_Cleared(size_t count, size_t size);
[[nodiscard]] void* MEMORY_Reserved(void* items, uint32_t count, uint32_t* capacity, size_t size);

#endif /* MEMORY_HEADER_GUARD */

