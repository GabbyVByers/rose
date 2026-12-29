
/*
 *   Header [world.h]
 */

#ifndef WORLD_HEADER_GUARD
#define WORLD_HEADER_GUARD

#include "maths.h"
#include <stdint.h>

typedef enum {
	WORLD_BIOME_PLAINS,
	WORLD_BIOME_FOREST,
	WORLD_BIOME_JUNGLE,
	WORLD_BIOME_DESERT,
	WORLD_BIOME_MARSH,
	WORLD_BIOME_TUNDRA,
	WORLD_BIOME_HILLS,
	WORLD_BIOME_MOUNTAINS,
	WORLD_BIOME_COUNT,
} WORLD_Biome;

typedef struct {
	uint32_t owner;
	uint32_t population;
	WORLD_Biome biome;
} WORLD_Province;

typedef struct {
	char name[64];
	MATHS_Color color;
	uint32_t capital;
} WORLD_Country;

typedef struct {
	struct { WORLD_Province* array; uint32_t count; uint32_t capacity; } provinces;
	struct { WORLD_Country* array; uint32_t count; uint32_t capacity; } countries;
} WORLD;

constexpr static uint32_t WORLD_NONE = UINT32_MAX;

[[nodiscard]] WORLD*   WORLD_Create(uint32_t province_count);
              void     WORLD_Destroy(WORLD* world);
[[nodiscard]] uint32_t WORLD_ProvinceCreate(WORLD* world, WORLD_Province province);
[[nodiscard]] uint32_t WORLD_CountryCreate(WORLD* world, WORLD_Country country);
[[nodiscard]] bool     WORLD_CountryExists(const WORLD* world, uint32_t country);

#endif /* WORLD_HEADER_GUARD */

