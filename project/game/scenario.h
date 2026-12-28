
/*
 *   Header [scenario.h]
 */

#ifndef SCENARIO_HEADER_GUARD
#define SCENARIO_HEADER_GUARD

#include "map.h"
#include "world.h"
#include <stddef.h>
#include <stdint.h>

typedef struct {
	const char* provinces;
	const char* countries;
	const char* population;
} SCENARIO_Paths;

typedef struct {
	ENGINE* engine;
	MAP* map;
	WORLD* world;
	char* notes;
	uint16_t* density_at;
	struct { uint64_t* array; uint32_t count; uint32_t capacity; } weights;
	bool population_changed;
} SCENARIO;

typedef struct SCENARIO_Save SCENARIO_Save;

[[nodiscard]] SCENARIO*      SCENARIO_Create(ENGINE* engine, SCENARIO_Paths paths);
              void           SCENARIO_Destroy(SCENARIO* scenario);
[[nodiscard]] bool           SCENARIO_Load(SCENARIO* scenario, SCENARIO_Paths paths, char* out_message, size_t message_size);
              void           SCENARIO_Refresh(SCENARIO* scenario);
              void           SCENARIO_Paint(SCENARIO* scenario, uint32_t x, uint32_t y, uint32_t province);
[[nodiscard]] uint32_t       SCENARIO_ProvinceCreate(SCENARIO* scenario);

[[nodiscard]] SCENARIO_Save* SCENARIO_SaveStart(const SCENARIO* scenario, const SCENARIO_Paths* targets, uint32_t target_count);
[[nodiscard]] bool           SCENARIO_SaveIsDone(const SCENARIO_Save* save);
[[nodiscard]] bool           SCENARIO_SaveFinish(SCENARIO_Save* save, char* out_message, size_t message_size);

#endif /* SCENARIO_HEADER_GUARD */

