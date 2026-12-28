
/*
 *   Source [world.c]
 */

#include "world.h"
#include <stdio.h>
#include <stdlib.h>

static constexpr uint32_t WORLD_INITIAL_CAPACITY = 64u;

static void* world_allocated(void*);
static void* world_reserved(void*, uint32_t, uint32_t*, size_t);

/*
 *   API
 */

WORLD* WORLD_Create(const uint32_t province_count)
{
	WORLD* const world = (WORLD*)world_allocated(calloc(1, sizeof(*world)));
	uint32_t i = 0;
	
	for (i = 0; i < province_count; i++) {
		(void)WORLD_ProvinceCreate(world, (WORLD_Province) { .owner = WORLD_NONE });
	}
	
	return world;
}

void WORLD_Destroy(WORLD* const world)
{
	if (world == nullptr) {
		return;
	}
	
	free(world->provinces.array);
	free(world->countries.array);
	free(world);
}

void WORLD_DistributePopulation(WORLD* const world, const uint32_t population, const uint64_t* const weights)
{
	uint64_t total = 0, reached = 0;
	uint32_t given = 0, i = 0;
	
	for (i = 0; i < world->provinces.count; i++) {
		total += weights[i];
	}
	
	for (i = 0; i < world->provinces.count && total > 0; i++) {
		uint32_t goal = 0;
		reached += weights[i];
		goal = (uint32_t)((double)reached / (double)total * (double)population);
		world->provinces.array[i].population = goal - given;
		given = goal;
	}
}

uint32_t WORLD_ProvinceCreate(WORLD* const world, const WORLD_Province province)
{
	world->provinces.array = (WORLD_Province*)world_reserved(world->provinces.array, world->provinces.count, &world->provinces.capacity, sizeof(province));
	world->provinces.array[world->provinces.count] = province;
	world->provinces.count++;
	return world->provinces.count - 1u;
}

uint32_t WORLD_CountryCreate(WORLD* const world, const WORLD_Country country)
{
	world->countries.array = (WORLD_Country*)world_reserved(world->countries.array, world->countries.count, &world->countries.capacity, sizeof(country));
	world->countries.array[world->countries.count] = country;
	world->countries.count++;
	return world->countries.count - 1u;
}

bool WORLD_CountryExists(const WORLD* const world, const uint32_t country)
{
	return country < world->countries.count && world->countries.array[country].name[0] != '\0';
}

/*
 *   Internal
 */

static void* world_allocated(void* const memory)
{
	if (memory == nullptr) {
		fputs("out of memory\n", stderr);
		exit(EXIT_FAILURE);
	}
	
	return memory;
}

static void* world_reserved(void* const items, const uint32_t count, uint32_t* const capacity, const size_t size)
{
	if (count < *capacity) {
		return items;
	}
	
	*capacity = (*capacity > 0) ? (*capacity * 2u) : WORLD_INITIAL_CAPACITY;
	return world_allocated(realloc(items, *capacity * size));
}

