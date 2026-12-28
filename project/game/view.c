
/*
 *   Source [view.c]
 */

#include "view.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static constexpr float VIEW_DENSITY_MAXIMUM = 50000.0f;
static constexpr float VIEW_DENSITY_DARKEST_RED = 1.78f;
static constexpr ENGINE_Color VIEW_COLOR_UNOWNED = { .r = 0.62f, .g = 0.6f, .b = 0.54f, .a = 1.0f };

static ENGINE_Color view_population_color(uint32_t, uint32_t);

/*
 *   API
 */

VIEW* VIEW_Create(ENGINE* const engine, const char* const font)
{
	VIEW* const view = (VIEW*)calloc(1, sizeof(*view));
	
	if (view == nullptr) {
		fputs("out of memory\n", stderr);
		exit(EXIT_FAILURE);
	}
	
	view->mode = VIEW_COUNTRIES;
	view->has_names = true;
	view->names = NAMES_Create(engine, font);
	return view;
}

void VIEW_Destroy(VIEW* const view)
{
	if (view == nullptr) {
		return;
	}
	
	NAMES_Destroy(view->names);
	free(view);
}

void VIEW_Update(VIEW* const view, SCENARIO* const scenario)
{
	const WORLD* const world = scenario->world;
	uint32_t i = 0;
	SCENARIO_Refresh(scenario);
	
	for (i = 0; i < world->provinces.count; i++) {
		const WORLD_Province* const province = &world->provinces.array[i];
		ENGINE_Color color = ENGINE_COLOR_CLEAR;
		uint32_t group = i;
		
		switch (view->mode) {
			case (VIEW_COUNTRIES): {
				color = (province->owner == WORLD_NONE) ? VIEW_COLOR_UNOWNED : world->countries.array[province->owner].color;
				group = province->owner;
			} break;
			
			case (VIEW_POPULATION): {
				color = view_population_color(province->population, MAP_ProvinceGet(scenario->map, i)->area);
			} break;
			
			default: break;
		}
		
		MAP_ProvinceSetColor(scenario->map, i, color);
		MAP_ProvinceSetGroup(scenario->map, i, group);
	}
}

void VIEW_HighlightHovered(const VIEW* const view, MAP* const map)
{
	const uint32_t hovered = MAP_ProvinceHovered(map);
	const MAP_Province* province = nullptr;
	uint32_t i = 0;
	
	if (view->mode != VIEW_PROVINCES || hovered == MAP_NONE) {
		return;
	}
	
	province = MAP_ProvinceGet(map, hovered);
	MAP_ProvinceHighlight(map, hovered, ENGINE_COLOR_RED);
	
	for (i = 0; i < province->neighbours.count; i++) {
		MAP_ProvinceHighlight(map, province->neighbours.array[i], ENGINE_COLOR_WHITE);
	}
}

void VIEW_Draw(VIEW* const view, SCENARIO* const scenario)
{
	MAP_Draw(scenario->map);
	
	if (view->has_names) {
		NAMES_Draw(view->names, scenario->map, scenario->world);
	}
}

/*
 *   Internal
 */

static ENGINE_Color view_population_color(const uint32_t population, const uint32_t area)
{
	const float density = (area > 0) ? ((float)population / (float)area) : 0.0f;
	const float red = VIEW_DENSITY_DARKEST_RED * cbrtf(ENGINE_Clamp(density / VIEW_DENSITY_MAXIMUM, 0.0f, 1.0f));
	const float white = 1.0f - ENGINE_Clamp(red, 0.0f, 1.0f);
	return (ENGINE_Color) { .r = 1.0f - ENGINE_Clamp(red - 1.0f, 0.0f, 1.0f), .g = white, .b = white, .a = 1.0f };
}

