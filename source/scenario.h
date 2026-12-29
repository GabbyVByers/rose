
/*
 *   Header [scenario.h]
 */

#ifndef SCENARIO_HEADER_GUARD
#define SCENARIO_HEADER_GUARD

#include "map.h"
#include "world.h"
#include <stddef.h>
#include <stdint.h>

typedef enum {
	SCENARIO_FILE_PROVINCES,
	SCENARIO_FILE_COUNTRIES,
	SCENARIO_FILE_COUNT,
} SCENARIO_File;

typedef struct {
	uint16_t density : 12;
	uint16_t biome : 4;
} SCENARIO_Ground;

typedef struct {
	uint64_t people;
	uint32_t biomes[WORLD_BIOME_COUNT + 1];
} SCENARIO_Tally;

typedef struct {
	GPU* gpu;
	MAP* map;
	WORLD* world;
	uint32_t selected;
	uint32_t width;
	uint32_t height;
	SCENARIO_Ground* ground_at;
	struct { SCENARIO_Tally* array; uint32_t count; uint32_t capacity; } tallies;
	bool tallies_changed;
	uint32_t version;
} SCENARIO;

typedef struct SCENARIO_Save SCENARIO_Save;

constexpr static char SCENARIO_FILES[SCENARIO_FILE_COUNT][16] = {
	[SCENARIO_FILE_PROVINCES] = "world.png",
	[SCENARIO_FILE_COUNTRIES] = "countries.json",
};

[[nodiscard]] SCENARIO*      SCENARIO_Create(GPU* gpu, const char* folder);
              void           SCENARIO_Destroy(SCENARIO* scenario);
[[nodiscard]] bool           SCENARIO_Load(SCENARIO* scenario, const char* folder, char* out_message, size_t message_size);
              void           SCENARIO_Refresh(SCENARIO* scenario);
              void           SCENARIO_Paint(SCENARIO* scenario, uint32_t x, uint32_t y, uint32_t province);
[[nodiscard]] uint32_t       SCENARIO_ProvinceCreate(SCENARIO* scenario);
              void           SCENARIO_ProvinceSetOwner(SCENARIO* scenario, uint32_t province, uint32_t owner);
              void           SCENARIO_CountrySet(SCENARIO* scenario, uint32_t country, WORLD_Country value);
[[nodiscard]] uint32_t       SCENARIO_CountryCapital(const SCENARIO* scenario, uint32_t country);

[[nodiscard]] SCENARIO_Save* SCENARIO_SaveStart(const SCENARIO* scenario, const char* folder);
[[nodiscard]] bool           SCENARIO_SaveIsDone(const SCENARIO_Save* save);
[[nodiscard]] bool           SCENARIO_SaveFinish(SCENARIO_Save* save, char* out_message, size_t message_size);

#endif /* SCENARIO_HEADER_GUARD */

