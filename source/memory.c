
/*
 *   Source [memory.c]
 */

#include "memory.h"
#include <stdio.h>
#include <stdlib.h>

constexpr static uint32_t MEMORY_INITIAL_CAPACITY = 64u;

static void* memory_checked(void*);

/*
 *   API
 */

void* MEMORY_Cleared(const size_t count, const size_t size)
{
	return memory_checked(calloc((count > 0) ? count : 1u, size));
}

void* MEMORY_Reserved(void* const items, const uint32_t count, uint32_t* const capacity, const size_t size)
{
	if (count < *capacity) {
		return items;
	}
	
	while (count >= *capacity) {
		*capacity = (*capacity > 0) ? (*capacity * 2u) : MEMORY_INITIAL_CAPACITY;
	}
	
	return memory_checked(realloc(items, *capacity * size));
}

/*
 *   Internal
 */

static void* memory_checked(void* const memory)
{
	if (memory == nullptr) {
		fputs("out of memory\n", stderr);
		exit(EXIT_FAILURE);
	}
	
	return memory;
}

