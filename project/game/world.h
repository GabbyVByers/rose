
/*
 *   Header [world.h]
 */

#ifndef WORLD_HEADER_GUARD
#define WORLD_HEADER_GUARD

#include "engine.h"
#include <stdint.h>

typedef struct {
	uint32_t owner;
	uint32_t population;
} WORLD_Province;

typedef struct {
	char name[64];
	ENGINE_Color color;
} WORLD_Country;

typedef struct {
	struct { WORLD_Province* array; uint32_t count; uint32_t capacity; } provinces;
	struct { WORLD_Country* array; uint32_t count; uint32_t capacity; } countries;
} WORLD;

static constexpr uint32_t WORLD_NONE = UINT32_MAX;
static constexpr uint32_t WORLD_POPULATION_1836 = 1'196'838'401u;

[[nodiscard]] WORLD*   WORLD_Create(uint32_t province_count);
              void     WORLD_Destroy(WORLD* world);
              void     WORLD_DistributePopulation(WORLD* world, uint32_t population, const uint64_t* weights);
[[nodiscard]] uint32_t WORLD_ProvinceCreate(WORLD* world, WORLD_Province province);
[[nodiscard]] uint32_t WORLD_CountryCreate(WORLD* world, WORLD_Country country);
[[nodiscard]] bool     WORLD_CountryExists(const WORLD* world, uint32_t country);

#endif /* WORLD_HEADER_GUARD */

