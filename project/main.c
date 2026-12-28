
/*
 *   Source [main.c]
 */

#include "game/engine.h"
#include "game/scenario.h"
#include "game/view.h"
#include "game/editor.h"

typedef int8_t  Int8;
typedef int16_t Int16;
typedef int32_t Int32;
typedef int64_t Int64;

typedef uint8_t  uInt8;
typedef uint16_t uInt16;
typedef uint32_t uInt32;
typedef uint64_t uInt64;

int main(void)
{
	ENGINE* engine = ENGINE_Create("My Window", 1920, 1080);
	
	SCENARIO* scenario = SCENARIO_Create(engine, (SCENARIO_Paths) {
		.provinces = "assets/textures/world.png",
		.countries = "assets/data/countries_1836.txt",
		.population = "assets/textures/world_population_1836.png",
	});
	
	const SCENARIO_Paths targets[] = {
		{ .provinces = GAME_PROJECT_DIR "/assets/textures/world.png", .countries = GAME_PROJECT_DIR "/assets/data/countries_1836.txt" },
		{ .provinces = "assets/textures/world.png", .countries = "assets/data/countries_1836.txt" },
	};
	
	VIEW* view = VIEW_Create(engine, "assets/fonts/MarcellusSC-Regular.ttf");
	EDITOR* editor = EDITOR_Create(engine, scenario, view, (EDITOR_Options) {
		.font = "assets/fonts/FiraSans-Regular.ttf",
		.copies = GAME_PROJECT_DIR "/saves",
		.targets = targets,
		.target_count = sizeof(targets) / sizeof(targets[0]),
	});
	
	while (ENGINE_FrameBegin(engine, MAP_COLOR_OCEAN)) {
		EDITOR_Update(editor);
		VIEW_Update(view, scenario);
		VIEW_Draw(view, scenario);
		EDITOR_Draw(editor);
		ENGINE_FrameEnd(engine);
	}
	
	EDITOR_Destroy(editor);
	VIEW_Destroy(view);
	SCENARIO_Destroy(scenario);
	ENGINE_Destroy(engine);
}

