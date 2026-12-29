
/*
 *   Source [world.c]
 */

#include "world.h"
#include "memory.h"
#include <stdlib.h>

/*
 *   API
 */

WORLD* WORLD_Create(const uint32_t province_count)
{
	WORLD* const world = MEMORY_CREATE(WORLD, 1);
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

uint32_t WORLD_ProvinceCreate(WORLD* const world, const WORLD_Province province)
{
	MEMORY_PUSH(&world->provinces, province);
	return world->provinces.count - 1u;
}

uint32_t WORLD_CountryCreate(WORLD* const world, const WORLD_Country country)
{
	MEMORY_PUSH(&world->countries, country);
	return world->countries.count - 1u;
}

bool WORLD_CountryExists(const WORLD* const world, const uint32_t country)
{
	return country < world->countries.count && world->countries.array[country].name[0] != '\0';
}

