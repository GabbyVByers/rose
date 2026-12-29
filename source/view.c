
/*
 *   Source [view.c]
 */

#include "view.h"
#include "input.h"
#include "memory.h"
#include <math.h>
#include <stdlib.h>

constexpr static float VIEW_DENSITY_MAXIMUM = 50000.0f;
constexpr static float VIEW_DENSITY_DARKEST_RED = 1.78f;
constexpr static float VIEW_GRAIN_SIZE = 128.0f;
constexpr static float VIEW_GRAIN_STRENGTH = 0.283f;
constexpr static MATHS_Color VIEW_COLOR_UNOWNED = { .r = 0.62f, .g = 0.6f, .b = 0.54f, .a = 1.0f };

constexpr static MATHS_Color view_biome_colors[WORLD_BIOME_COUNT] = {
	[WORLD_BIOME_PLAINS] = { .r = 0.56f, .g = 0.62f, .b = 0.325f, .a = 1.0f },
	[WORLD_BIOME_FOREST] = { .r = 0.225f, .g = 0.37f, .b = 0.19f, .a = 1.0f },
	[WORLD_BIOME_JUNGLE] = { .r = 0.105f, .g = 0.365f, .b = 0.16f, .a = 1.0f },
	[WORLD_BIOME_DESERT] = { .r = 0.86f, .g = 0.705f, .b = 0.47f, .a = 1.0f },
	[WORLD_BIOME_MARSH] = { .r = 0.35f, .g = 0.43f, .b = 0.33f, .a = 1.0f },
	[WORLD_BIOME_TUNDRA] = { .r = 0.735f, .g = 0.765f, .b = 0.75f, .a = 1.0f },
	[WORLD_BIOME_HILLS] = { .r = 0.56f, .g = 0.52f, .b = 0.3f, .a = 1.0f },
	[WORLD_BIOME_MOUNTAINS] = { .r = 0.5f, .g = 0.48f, .b = 0.465f, .a = 1.0f },
};

static MATHS_Color view_population_color(uint32_t, uint32_t);

/*
 *   API
 */

VIEW* VIEW_Create(GPU* const gpu, const char* const font)
{
	VIEW* const view = MEMORY_CREATE(VIEW, 1);
	view->names = NAMES_Create(gpu, font);
	view->capitals = CAPITALS_Create(gpu);
	view->is_open = true;
	return view;
}

void VIEW_Destroy(VIEW* const view)
{
	if (view == nullptr) {
		return;
	}
	
	NAMES_Destroy(view->names);
	CAPITALS_Destroy(view->capitals);
	free(view);
}

void VIEW_ShowWindow(VIEW* const view, GUI* const gui, const MAP* const map)
{
	GUI_WindowBegin(gui, "Map [F2]", &view->is_open, 1.0f);
	GUI_Text(gui, "Zoom %.2f\t%.0f fps", (double)MAP_Zoom(map), (double)input.fps.rate);
	GUI_Columns(gui, 3);
	GUI_Choice(gui, "Provinces [1]", &settings.mode, SETTINGS_PROVINCES);
	GUI_Choice(gui, "Countries [2]", &settings.mode, SETTINGS_COUNTRIES);
	GUI_Choice(gui, "People [3]", &settings.mode, SETTINGS_PEOPLE);
	GUI_WindowEnd(gui);
}

void VIEW_Update(SCENARIO* const scenario)
{
	const WORLD* const world = scenario->world;
	const bool has_countries = settings.mode == SETTINGS_COUNTRIES;
	const float grain_size = VIEW_GRAIN_SIZE * settings.texture_size / 100.0f;
	const float grain_strength = has_countries ? (VIEW_GRAIN_STRENGTH * settings.texture_strength / 100.0f) : 0.0f;
	uint32_t i = 0;
	SCENARIO_Refresh(scenario);
	MAP_SetGrain(scenario->map, grain_size, grain_strength);
	MAP_SetBorders(scenario->map, settings.province_borders, has_countries ? settings.country_borders : settings.province_borders, settings.selected_borders);
	
	for (i = 0; i < world->provinces.count; i++) {
		const WORLD_Province* const province = &world->provinces.array[i];
		MATHS_Color color = MATHS_COLOR_CLEAR;
		uint32_t group = i;
		
		switch (settings.mode) {
			case (SETTINGS_COUNTRIES): {
				color = (province->owner == WORLD_NONE) ? VIEW_COLOR_UNOWNED : world->countries.array[province->owner].color;
				color = MATHS_ColorLerp(view_biome_colors[province->biome], color, settings.country_tint / 100.0f);
				group = province->owner;
			} break;
			
			case (SETTINGS_PEOPLE): {
				color = view_population_color(province->population, MAP_ProvinceGet(scenario->map, i)->area);
			} break;
			
			default: break;
		}
		
		MAP_ProvinceSetColor(scenario->map, i, color);
		MAP_ProvinceSetGroup(scenario->map, i, group);
	}
}

void VIEW_Draw(VIEW* const view, SCENARIO* const scenario)
{
	const float zoom = MAP_Zoom(scenario->map);
	
	if (scenario->selected != MAP_NONE) {
		MAP_ProvinceHighlightBorder(scenario->map, scenario->selected, MATHS_COLOR_WHITE);
	}
	
	MAP_Draw(scenario->map);
	
	if (settings.has_stars && zoom >= settings.stars_zoom) {
		CAPITALS_Draw(view->capitals, scenario);
	}
	
	if (settings.has_names && zoom <= settings.names_zoom) {
		NAMES_Draw(view->names, scenario);
	}
}

/*
 *   Internal
 */

static MATHS_Color view_population_color(const uint32_t population, const uint32_t area)
{
	const float density = (area > 0) ? ((float)population / (float)area) : 0.0f;
	const float red = VIEW_DENSITY_DARKEST_RED * cbrtf(MATHS_Clamp(density / VIEW_DENSITY_MAXIMUM, 0.0f, 1.0f));
	const float white = 1.0f - MATHS_Clamp(red, 0.0f, 1.0f);
	return (MATHS_Color) { .r = 1.0f - MATHS_Clamp(red - 1.0f, 0.0f, 1.0f), .g = white, .b = white, .a = 1.0f };
}

