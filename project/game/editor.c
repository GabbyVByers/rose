
/*
 *   Source [editor.c]
 */

#include "editor.h"
#include "ui.h"
#include <SDL3/SDL.h>
#include <assert.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define EDITOR_PUSH(list, ...) ((list)->array =              \
	(typeof((list)->array))editor_reserved((list)->array,    \
	(list)->count,                                           \
	&(list)->capacity,                                       \
	sizeof(*(list)->array)),                                 \
	(list)->array[(list)->count++] = (__VA_ARGS__))

static constexpr uint32_t EDITOR_NONE = UINT32_MAX;
static constexpr uint32_t EDITOR_INITIAL_CAPACITY = 64u;
static constexpr uint32_t EDITOR_TARGET_MAXIMUM = 4u;
static constexpr uint32_t EDITOR_CRUMB_SIZE = 40u;
static constexpr uint32_t EDITOR_CUT_SIZE = 6u;
static constexpr uint32_t EDITOR_TINY_AREA = 14u;
static constexpr uint32_t EDITOR_SMOOTH_WINDOW = 25u;
static constexpr int EDITOR_BRUSH_MAXIMUM = 150;
static constexpr size_t EDITOR_PATH_SIZE = 1024u;
static constexpr size_t EDITOR_FOLDER_SIZE = 768u;
static constexpr size_t EDITOR_NAME_SIZE = 64u;
static constexpr size_t EDITOR_MESSAGE_SIZE = 512u;

static constexpr char EDITOR_AUTOSAVE[] = "autosave";
static constexpr double EDITOR_MESSAGE_TIME = 7.0;
static constexpr double EDITOR_AUTOSAVE_TIME = 120.0;
static constexpr double EDITOR_SMOOTH_TIME = 0.03;
static constexpr double EDITOR_CONFIRM_TIME = 3.0;

static constexpr ENGINE_Color EDITOR_COLOR_SELECTED = { .r = 1.0f, .g = 0.87f, .b = 0.2f, .a = 1.0f };
static constexpr ENGINE_Color EDITOR_COLOR_POINTED = { .r = 1.0f, .g = 1.0f, .b = 1.0f, .a = 1.0f };
static constexpr ENGINE_Color EDITOR_COLOR_SELECTED_TINT = { .r = 1.0f, .g = 0.8f, .b = 0.1f, .a = 0.35f };
static constexpr ENGINE_Color EDITOR_COLOR_POINTED_TINT = { .r = 0.0f, .g = 0.0f, .b = 0.0f, .a = 0.16f };
static constexpr ENGINE_Color EDITOR_COLOR_LISTED = { .r = 1.0f, .g = 1.0f, .b = 1.0f, .a = 0.4f };
static constexpr ENGINE_Color EDITOR_COLOR_SHADE = { .r = 0.0f, .g = 0.0f, .b = 0.0f, .a = 0.6f };
static constexpr ENGINE_Color EDITOR_COLOR_WARNING = { .r = 1.0f, .g = 0.72f, .b = 0.3f, .a = 1.0f };
static constexpr ENGINE_Color EDITOR_COLOR_GOOD = { .r = 0.45f, .g = 0.85f, .b = 0.55f, .a = 1.0f };

static constexpr int editor_side_x[4] = { 1, 0, -1, 0 };
static constexpr int editor_side_y[4] = { 0, 1, 0, -1 };

typedef enum {
	EDITOR_TOOL_SELECT,
	EDITOR_TOOL_BRUSH,
	EDITOR_TOOL_NEW,
	EDITOR_TOOL_MERGE,
	EDITOR_TOOL_CUT,
	EDITOR_TOOL_SMOOTH,
	EDITOR_TOOL_COUNTRY,
	EDITOR_TOOL_COUNT,
} editor_tool;

typedef enum {
	EDITOR_CHANGE_PIXEL,
	EDITOR_CHANGE_OWNER,
	EDITOR_CHANGE_COUNTRY,
} editor_change_kind;

typedef enum {
	EDITOR_SORT_NAME,
	EDITOR_SORT_PROVINCES,
	EDITOR_SORT_PEOPLE,
} editor_sort;

typedef enum {
	EDITOR_PROBLEM_TINY,
	EDITOR_PROBLEM_SCATTERED,
	EDITOR_PROBLEM_UNOWNED,
	EDITOR_PROBLEM_COUNT,
} editor_problem;

typedef struct {
	editor_change_kind kind;
	uint32_t target;
	uint32_t before;
	uint32_t after;
} editor_change;

typedef struct {
	char name[EDITOR_NAME_SIZE];
	uint32_t first;
	uint32_t first_value;
} editor_step;

typedef struct {
	int x;
	int y;
} editor_pixel;

typedef struct {
	uint32_t country;
	uint32_t provinces;
	uint64_t people;
} editor_total;

typedef struct {
	char provinces[EDITOR_PATH_SIZE];
	char countries[EDITOR_PATH_SIZE];
} editor_files;

typedef struct {
	char name[EDITOR_NAME_SIZE];
	bool is_main;
	bool is_quiet;
} editor_request;

typedef struct {
	editor_pixel* array;
	uint32_t count;
	uint32_t capacity;
} editor_pixels;

struct EDITOR {
	ENGINE* engine;
	SCENARIO* scenario;
	VIEW* view;
	UI* ui;
	editor_files targets[EDITOR_TARGET_MAXIMUM];
	uint32_t target_count;
	char copies[EDITOR_FOLDER_SIZE];
	bool is_hidden;
	editor_tool tool;
	int brush_size;
	bool uses_selected;
	bool is_coast_locked;
	bool is_country_locked;
	bool absorbs_crumbs;
	bool merges_pieces;
	uint32_t province;
	uint32_t country;
	struct { bool is_active; uint32_t province; uint32_t country; ENGINE_Vec2 last; double smoothed; } stroke;
	editor_pixels path;
	editor_pixels pixels;
	uint32_t large_piece;
	struct { ENGINE_Vec2* array; uint32_t count; uint32_t capacity; } trail;
	struct { uint32_t* array; uint32_t count; uint32_t capacity; } labels;
	struct { editor_change* array; uint32_t count; uint32_t capacity; } changes;
	struct { WORLD_Country* array; uint32_t count; uint32_t capacity; } values;
	struct { editor_step* array; uint32_t count; uint32_t capacity; } steps;
	bool is_step_open;
	uint32_t position;
	uint32_t saved_position;
	uint32_t revision;
	uint32_t autosaved_revision;
	double autosaved_at;
	struct { editor_total* array; uint32_t count; uint32_t capacity; } totals;
	editor_sort sort;
	char search[EDITOR_NAME_SIZE];
	char name[EDITOR_NAME_SIZE];
	uint32_t named_country;
	bool wants_name;
	struct { bool is_active; uint32_t country; WORLD_Country before; } edit;
	uint32_t listed;
	bool reveals_country;
	struct { uint32_t revision; uint32_t counts[EDITOR_PROBLEM_COUNT]; uint32_t last[EDITOR_PROBLEM_COUNT]; } problems;
	struct { char (*array)[EDITOR_NAME_SIZE]; uint32_t count; uint32_t capacity; } saved_copies;
	uint32_t chosen_copy;
	char copy_name[EDITOR_NAME_SIZE];
	SCENARIO_Save* save;
	editor_request saving;
	uint32_t saving_position;
	struct { editor_request* array; uint32_t count; uint32_t capacity; } requests;
	bool has_backup;
	double revert_asked_at;
	char message[EDITOR_MESSAGE_SIZE];
	double message_at;
	bool is_message_bad;
};

static void* editor_allocated(void*);
static void* editor_reserved(void*, uint32_t, uint32_t*, size_t);
static void editor_say(EDITOR*, bool, const char*, ...) __attribute__((format(gnu_printf, 3, 4)));
static void editor_resolve_path(char*, size_t, const char*);
static void editor_begin_step(EDITOR*, const char*);
static void editor_end_step(EDITOR*);
static void editor_apply(EDITOR*, const editor_change*, bool);
static void editor_undo(EDITOR*);
static void editor_redo(EDITOR*);
static bool editor_has_unsaved(const EDITOR*);
static void editor_set_pixel(EDITOR*, int, int, uint32_t);
static void editor_set_owner(EDITOR*, uint32_t, uint32_t);
static void editor_set_country(EDITOR*, uint32_t, WORLD_Country, WORLD_Country);
static void editor_start_edit(EDITOR*, WORLD_Country);
static void editor_finish_edit(EDITOR*);
static bool editor_may_paint(const EDITOR*, uint32_t, uint32_t);
static uint32_t editor_owner(const EDITOR*, uint32_t);
static uint32_t editor_province_at(const EDITOR*, int, int);
static void editor_shortcuts(EDITOR*);
static void editor_use_tool(EDITOR*, bool);
static void editor_start_stroke(EDITOR*, ENGINE_Vec2);
static void editor_continue_stroke(EDITOR*, ENGINE_Vec2);
static void editor_finish_stroke(EDITOR*);
static void editor_cancel_stroke(EDITOR*);
static void editor_pick(EDITOR*, ENGINE_Vec2);
static void editor_choose_country(EDITOR*, uint32_t);
static editor_pixel editor_pixel_of(ENGINE_Vec2);
static void editor_collect_line(EDITOR*, editor_pixel, editor_pixel);
static void editor_collect_brush(EDITOR*, ENGINE_Vec2, ENGINE_Vec2);
static void editor_smooth(EDITOR*);
static uint32_t editor_smoothed(const EDITOR*, editor_pixel, uint32_t);
static void editor_merge(EDITOR*, editor_pixel);
static void editor_collect_piece(EDITOR*, editor_pixel, uint32_t);
static void editor_cut(EDITOR*);
static uint32_t editor_cut_target(const EDITOR*);
static void editor_extend_cut(EDITOR*, uint32_t);
static uint32_t editor_label_side(EDITOR*, editor_pixel, uint32_t, MAP_Box);
static void editor_absorb_crumbs(EDITOR*);
static void editor_absorb_crumb(EDITOR*, editor_pixel, uint32_t);
static void editor_report_lost_provinces(EDITOR*);
static void editor_highlight(EDITOR*, ENGINE_Vec2, bool);
static void editor_draw_tool(EDITOR*, ENGINE_Vec2);
static void editor_focus_province(EDITOR*, uint32_t);
static void editor_focus_country(EDITOR*, uint32_t);
static void editor_focus_box(EDITOR*, MAP_Box);
static uint32_t editor_create_country(EDITOR*);
static void editor_delete_country(EDITOR*, uint32_t);
static void editor_count_countries(EDITOR*);
static int editor_compare_names(const void*, const void*);
static int editor_compare_provinces(const void*, const void*);
static int editor_compare_people(const void*, const void*);
static void editor_find_problems(EDITOR*);
static bool editor_is_problem(const EDITOR*, editor_problem, uint32_t);
static void editor_visit_problem(EDITOR*, editor_problem);
static void editor_format_people(char*, size_t, uint64_t);
static void editor_show_tools(EDITOR*);
static void editor_show_options(EDITOR*);
static void editor_show_view(EDITOR*);
static void editor_show_problems(EDITOR*);
static void editor_show_files(EDITOR*);
static void editor_show_province(EDITOR*);
static void editor_show_country(EDITOR*);
static void editor_show_countries(EDITOR*);
static void editor_show_status(EDITOR*, ENGINE_Vec2);
static void editor_request_save(EDITOR*, const char*, bool, bool);
static void editor_run_saves(EDITOR*, bool);
static void editor_finish_save(EDITOR*);
static void editor_back_up(EDITOR*);
static editor_files editor_copy_files(const EDITOR*, const char*);
static void editor_load(EDITOR*, editor_files, const char*, bool);
static void editor_find_copies(EDITOR*);
static void editor_clean_name(char*, bool);

/*
 *   API
 */

EDITOR* EDITOR_Create(ENGINE* const engine, SCENARIO* const scenario, VIEW* const view, const EDITOR_Options options)
{
	EDITOR* const e = (EDITOR*)editor_allocated(calloc(1, sizeof(*e)));
	SDL_PathInfo autosave = { .size = 0 }, current = { .size = 0 };
	uint32_t i = 0;
	e->engine = engine;
	e->scenario = scenario;
	e->view = view;
	e->ui = UI_Create(engine, options.font);
	e->tool = EDITOR_TOOL_BRUSH;
	e->brush_size = 9;
	e->is_coast_locked = true;
	e->absorbs_crumbs = true;
	e->province = EDITOR_NONE;
	e->country = WORLD_NONE;
	e->named_country = EDITOR_NONE;
	e->listed = EDITOR_NONE;
	e->chosen_copy = EDITOR_NONE;
	e->sort = EDITOR_SORT_PROVINCES;
	e->problems.revision = EDITOR_NONE;
	e->revert_asked_at = -EDITOR_CONFIRM_TIME;
	editor_resolve_path(e->copies, sizeof(e->copies), options.copies);
	
	for (i = 0; i < options.target_count && e->target_count < EDITOR_TARGET_MAXIMUM; i++) {
		editor_files* const files = &e->targets[e->target_count];
		editor_resolve_path(files->provinces, sizeof(files->provinces), options.targets[i].provinces);
		editor_resolve_path(files->countries, sizeof(files->countries), options.targets[i].countries);
		e->target_count += SDL_GetPathInfo(files->provinces, nullptr) ? 1u : 0u;
	}
	
	editor_find_copies(e);
	
	if (e->target_count > 0) {
		const editor_files files = editor_copy_files(e, EDITOR_AUTOSAVE);
		
		if (SDL_GetPathInfo(files.provinces, &autosave) && SDL_GetPathInfo(e->targets[0].provinces, &current) && autosave.modify_time > current.modify_time) {
			editor_say(e, true, "Unsaved work from last time is in the copy \"%s\". Load it under Files, Copies to continue with it.", EDITOR_AUTOSAVE);
		}
	}
	
	return e;
}

void EDITOR_Destroy(EDITOR* const e)
{
	if (e == nullptr) {
		return;
	}
	
	editor_finish_stroke(e);
	editor_finish_edit(e);
	
	if (editor_has_unsaved(e) && e->autosaved_revision != e->revision) {
		editor_request_save(e, EDITOR_AUTOSAVE, false, true);
	}
	
	editor_run_saves(e, true);
	UI_Destroy(e->ui);
	free(e->path.array);
	free(e->pixels.array);
	free(e->trail.array);
	free(e->labels.array);
	free(e->changes.array);
	free(e->values.array);
	free(e->steps.array);
	free(e->totals.array);
	free(e->saved_copies.array);
	free(e->requests.array);
	free(e);
}

void EDITOR_Update(EDITOR* const e)
{
	const double time = ENGINE_Time();
	const bool is_control = ENGINE_KeyboardPressing(e->engine, SDL_SCANCODE_LCTRL) || ENGINE_KeyboardPressing(e->engine, SDL_SCANCODE_RCTRL);
	const float scroll = ENGINE_MouseScroll(e->engine);
	ENGINE_Vec2 point = { .x = 0.0f };
	bool has_mouse = false;
	UI_Begin(e->ui);
	editor_shortcuts(e);
	has_mouse = !UI_HasMouse(e->ui);
	
	if (has_mouse && is_control && scroll != 0.0f && !e->is_hidden) {
		const int step = (e->brush_size + 9) / 10;
		e->brush_size += (scroll > 0.0f) ? step : -step;
		e->brush_size = (int)ENGINE_Clamp((float)e->brush_size, 1.0f, (float)EDITOR_BRUSH_MAXIMUM);
		MAP_Update(e->scenario->map, false);
	}
	
	else {
		MAP_Update(e->scenario->map, has_mouse);
	}
	
	point = MAP_FromScreen(e->scenario->map, ENGINE_MousePosition(e->engine));
	e->listed = EDITOR_NONE;
	
	if (e->is_hidden) {
		VIEW_HighlightHovered(e->view, e->scenario->map);
	}
	
	else {
		editor_use_tool(e, has_mouse);
		SCENARIO_Refresh(e->scenario);
		editor_count_countries(e);
		
		if (UI_WindowBegin(e->ui, "Map editor", (UI_WindowOptions) { .position = { .x = 12.0f, .y = 12.0f }, .width = 272.0f })) {
			editor_show_tools(e);
			editor_show_options(e);
			editor_show_view(e);
			editor_show_files(e);
			editor_show_problems(e);
		}
		
		UI_WindowEnd(e->ui);
		
		if (UI_WindowBegin(e->ui, "Province", (UI_WindowOptions) { .position = { .x = 12.0f, .y = 12.0f }, .width = 300.0f, .is_right = true })) {
			editor_show_province(e);
		}
		
		UI_WindowEnd(e->ui);
		
		if (UI_WindowBegin(e->ui, "Countries", (UI_WindowOptions) { .position = { .x = 12.0f, .y = 270.0f }, .width = 300.0f, .height = 740.0f, .is_right = true })) {
			editor_show_country(e);
			editor_show_countries(e);
		}
		
		UI_WindowEnd(e->ui);
		editor_show_status(e, point);
		editor_highlight(e, point, has_mouse);
	}
	
	UI_End(e->ui);
	
	if (editor_has_unsaved(e) && e->autosaved_revision != e->revision && time - e->autosaved_at > EDITOR_AUTOSAVE_TIME && !e->stroke.is_active) {
		editor_request_save(e, EDITOR_AUTOSAVE, false, true);
	}
	
	editor_run_saves(e, false);
}

void EDITOR_Draw(EDITOR* const e)
{
	if (!e->is_hidden) {
		UI_Draw(e->ui);
	}
}

/*
 *   Internal
 */

static void* editor_allocated(void* const memory)
{
	if (memory == nullptr) {
		fputs("out of memory\n", stderr);
		exit(EXIT_FAILURE);
	}
	
	return memory;
}

static void* editor_reserved(void* const items, const uint32_t count, uint32_t* const capacity, const size_t size)
{
	if (count < *capacity) {
		return items;
	}
	
	while (count >= *capacity) {
		*capacity = (*capacity > 0) ? (*capacity * 2u) : EDITOR_INITIAL_CAPACITY;
	}
	
	return editor_allocated(realloc(items, *capacity * size));
}

static void editor_say(EDITOR* const e, const bool is_bad, const char* const format, ...)
{
	va_list arguments = { 0 };
	va_start(arguments, format);
	vsnprintf(e->message, sizeof(e->message), format, arguments);
	va_end(arguments);
	e->message_at = ENGINE_Time();
	e->is_message_bad = is_bad;
}

static void editor_resolve_path(char* const out_path, const size_t size, const char* const path)
{
	const bool is_absolute = path[0] == '/' || path[0] == '\\' || (path[0] != '\0' && path[1] == ':');
	snprintf(out_path, size, "%s%s", is_absolute ? "" : SDL_GetBasePath(), path);
}

static void editor_begin_step(EDITOR* const e, const char* const name)
{
	editor_step step = { .first = 0 };
	assert(!e->is_step_open);
	
	if (e->position < e->steps.count) {
		e->changes.count = e->steps.array[e->position].first;
		e->values.count = e->steps.array[e->position].first_value;
		e->steps.count = e->position;
		e->saved_position = (e->saved_position != EDITOR_NONE && e->saved_position > e->position) ? EDITOR_NONE : e->saved_position;
	}
	
	step.first = e->changes.count;
	step.first_value = e->values.count;
	snprintf(step.name, sizeof(step.name), "%s", name);
	EDITOR_PUSH(&e->steps, step);
	e->is_step_open = true;
}

static void editor_end_step(EDITOR* const e)
{
	if (!e->is_step_open) {
		return;
	}
	
	e->is_step_open = false;
	
	if (e->steps.array[e->steps.count - 1u].first == e->changes.count) {
		e->steps.count--;
		return;
	}
	
	e->position = e->steps.count;
	e->revision++;
}

static void editor_apply(EDITOR* const e, const editor_change* const change, const bool is_undo)
{
	const uint32_t value = is_undo ? change->before : change->after;
	uint32_t width = 0, height = 0;
	
	switch (change->kind) {
		case (EDITOR_CHANGE_PIXEL): {
			MAP_Size(e->scenario->map, &width, &height);
			SCENARIO_Paint(e->scenario, change->target % width, change->target / width, value);
		} break;
		
		case (EDITOR_CHANGE_OWNER): {
			e->scenario->world->provinces.array[change->target].owner = value;
		} break;
		
		case (EDITOR_CHANGE_COUNTRY): {
			e->scenario->world->countries.array[change->target] = e->values.array[value];
			e->named_country = EDITOR_NONE;
		} break;
	}
}

static void editor_undo(EDITOR* const e)
{
	uint32_t i = 0, first = 0;
	editor_finish_edit(e);
	
	if (e->position == 0 || e->is_step_open) {
		return;
	}
	
	first = e->steps.array[e->position - 1u].first;
	i = (e->position < e->steps.count) ? e->steps.array[e->position].first : e->changes.count;
	
	while (i > first) {
		i--;
		editor_apply(e, &e->changes.array[i], true);
	}
	
	e->position--;
	e->revision++;
	editor_say(e, false, "Undid: %s", e->steps.array[e->position].name);
}

static void editor_redo(EDITOR* const e)
{
	uint32_t i = 0, last = 0;
	editor_finish_edit(e);
	
	if (e->position == e->steps.count || e->is_step_open) {
		return;
	}
	
	last = (e->position + 1u < e->steps.count) ? e->steps.array[e->position + 1u].first : e->changes.count;
	
	for (i = e->steps.array[e->position].first; i < last; i++) {
		editor_apply(e, &e->changes.array[i], false);
	}
	
	editor_say(e, false, "Redid: %s", e->steps.array[e->position].name);
	e->position++;
	e->revision++;
}

static bool editor_has_unsaved(const EDITOR* const e)
{
	return e->position != e->saved_position || e->edit.is_active;
}

static void editor_set_pixel(EDITOR* const e, const int x, const int y, const uint32_t province)
{
	const uint32_t before = MAP_ProvinceAtPixel(e->scenario->map, (uint32_t)x, (uint32_t)y);
	uint32_t width = 0, height = 0;
	
	if (before == province) {
		return;
	}
	
	MAP_Size(e->scenario->map, &width, &height);
	EDITOR_PUSH(&e->changes, (editor_change) {
		.kind = EDITOR_CHANGE_PIXEL,
		.target = (uint32_t)y * width + (uint32_t)x,
		.before = before,
		.after = province,
	});
	SCENARIO_Paint(e->scenario, (uint32_t)x, (uint32_t)y, province);
}

static void editor_set_owner(EDITOR* const e, const uint32_t province, const uint32_t owner)
{
	const uint32_t before = editor_owner(e, province);
	
	if (before == owner) {
		return;
	}
	
	EDITOR_PUSH(&e->changes, (editor_change) { .kind = EDITOR_CHANGE_OWNER, .target = province, .before = before, .after = owner });
	e->scenario->world->provinces.array[province].owner = owner;
}

static void editor_set_country(EDITOR* const e, const uint32_t country, const WORLD_Country before, const WORLD_Country after)
{
	EDITOR_PUSH(&e->values, before);
	EDITOR_PUSH(&e->values, after);
	EDITOR_PUSH(&e->changes, (editor_change) {
		.kind = EDITOR_CHANGE_COUNTRY,
		.target = country,
		.before = e->values.count - 2u,
		.after = e->values.count - 1u,
	});
	e->scenario->world->countries.array[country] = after;
}

static void editor_start_edit(EDITOR* const e, const WORLD_Country before)
{
	if (!e->edit.is_active && !e->is_step_open) {
		e->edit.is_active = true;
		e->edit.country = e->country;
		e->edit.before = before;
	}
}

static void editor_finish_edit(EDITOR* const e)
{
	const WORLD_Country before = e->edit.before;
	WORLD_Country after = { .name = "" };
	bool is_renamed = false, is_recolored = false;
	
	if (!e->edit.is_active) {
		return;
	}
	
	e->edit.is_active = false;
	e->named_country = EDITOR_NONE;
	after = e->scenario->world->countries.array[e->edit.country];
	editor_clean_name(after.name, false);
	is_renamed = strcmp(before.name, after.name) != 0;
	is_recolored = before.color.r != after.color.r || before.color.g != after.color.g || before.color.b != after.color.b;
	
	if (is_renamed || is_recolored) {
		editor_begin_step(e, is_renamed ? "rename country" : "recolor country");
		editor_set_country(e, e->edit.country, before, after);
		editor_end_step(e);
	}
}

static bool editor_may_paint(const EDITOR* const e, const uint32_t before, const uint32_t after)
{
	if (before == after || (e->is_coast_locked && (before == MAP_NONE || after == MAP_NONE))) {
		return false;
	}
	
	return !e->is_country_locked || before == MAP_NONE || after == MAP_NONE || editor_owner(e, before) == editor_owner(e, after);
}

static uint32_t editor_owner(const EDITOR* const e, const uint32_t province)
{
	return (province == MAP_NONE) ? WORLD_NONE : e->scenario->world->provinces.array[province].owner;
}

static uint32_t editor_province_at(const EDITOR* const e, const int x, const int y)
{
	return (x < 0 || y < 0) ? MAP_NONE : MAP_ProvinceAtPixel(e->scenario->map, (uint32_t)x, (uint32_t)y);
}

static void editor_shortcuts(EDITOR* const e)
{
	static constexpr SDL_Scancode tool_keys[EDITOR_TOOL_COUNT] = {
		SDL_SCANCODE_V, SDL_SCANCODE_B, SDL_SCANCODE_N, SDL_SCANCODE_M, SDL_SCANCODE_X, SDL_SCANCODE_S, SDL_SCANCODE_C,
	};
	static constexpr SDL_Scancode mode_keys[VIEW_MODE_COUNT] = { SDL_SCANCODE_1, SDL_SCANCODE_2, SDL_SCANCODE_3 };
	const bool is_control = ENGINE_KeyboardPressing(e->engine, SDL_SCANCODE_LCTRL) || ENGINE_KeyboardPressing(e->engine, SDL_SCANCODE_RCTRL);
	const bool is_shift = ENGINE_KeyboardPressing(e->engine, SDL_SCANCODE_LSHIFT) || ENGINE_KeyboardPressing(e->engine, SDL_SCANCODE_RSHIFT);
	const int step = (e->brush_size + 9) / 10;
	uint32_t i = 0;
	
	if (ENGINE_KeyboardPressed(e->engine, SDL_SCANCODE_F1)) {
		editor_finish_stroke(e);
		editor_finish_edit(e);
		e->is_hidden = !e->is_hidden;
	}
	
	if (is_control && ENGINE_KeyboardPressed(e->engine, SDL_SCANCODE_S)) {
		editor_finish_stroke(e);
		editor_finish_edit(e);
		editor_request_save(e, "", true, false);
	}
	
	if (UI_HasKeyboard(e->ui)) {
		return;
	}
	
	for (i = 0; i < VIEW_MODE_COUNT; i++) {
		if (ENGINE_KeyboardPressed(e->engine, mode_keys[i])) {
			e->view->mode = (VIEW_Mode)i;
		}
	}
	
	if (e->is_hidden) {
		return;
	}
	
	if (is_control && ENGINE_KeyboardPressed(e->engine, SDL_SCANCODE_Z) && !is_shift) {
		editor_undo(e);
	}
	
	if (is_control && (ENGINE_KeyboardPressed(e->engine, SDL_SCANCODE_Y) || (ENGINE_KeyboardPressed(e->engine, SDL_SCANCODE_Z) && is_shift))) {
		editor_redo(e);
	}
	
	for (i = 0; i < EDITOR_TOOL_COUNT && !is_control && !e->stroke.is_active; i++) {
		if (ENGINE_KeyboardPressed(e->engine, tool_keys[i])) {
			e->tool = (editor_tool)i;
		}
	}
	
	if (ENGINE_KeyboardPressed(e->engine, SDL_SCANCODE_LEFTBRACKET)) {
		e->brush_size = (e->brush_size - step < 1) ? 1 : (e->brush_size - step);
	}
	
	if (ENGINE_KeyboardPressed(e->engine, SDL_SCANCODE_RIGHTBRACKET)) {
		e->brush_size = (e->brush_size + step > EDITOR_BRUSH_MAXIMUM) ? EDITOR_BRUSH_MAXIMUM : (e->brush_size + step);
	}
	
	if (ENGINE_KeyboardPressed(e->engine, SDL_SCANCODE_F) && !is_control && e->province != EDITOR_NONE) {
		editor_focus_province(e, e->province);
	}
	
	if (ENGINE_KeyboardPressed(e->engine, SDL_SCANCODE_ESCAPE)) {
		editor_cancel_stroke(e);
	}
}

static void editor_use_tool(EDITOR* const e, const bool has_mouse)
{
	const ENGINE_Vec2 point = MAP_FromScreen(e->scenario->map, ENGINE_MousePosition(e->engine));
	
	if (has_mouse && ENGINE_MousePressed(e->engine, SDL_BUTTON_RIGHT) && !e->stroke.is_active) {
		editor_pick(e, point);
	}
	
	if (has_mouse && ENGINE_MousePressed(e->engine, SDL_BUTTON_LEFT) && !e->stroke.is_active) {
		editor_start_stroke(e, point);
	}
	
	if (e->stroke.is_active) {
		editor_continue_stroke(e, point);
	}
	
	if (e->stroke.is_active && !ENGINE_MousePressing(e->engine, SDL_BUTTON_LEFT)) {
		editor_finish_stroke(e);
	}
}

static void editor_start_stroke(EDITOR* const e, const ENGINE_Vec2 point)
{
	static constexpr char names[EDITOR_TOOL_COUNT][EDITOR_NAME_SIZE] = {
		"select", "brush stroke", "new province", "merge provinces", "cut province", "smooth borders", "assign provinces",
	};
	const bool is_shift = ENGINE_KeyboardPressing(e->engine, SDL_SCANCODE_LSHIFT) || ENGINE_KeyboardPressing(e->engine, SDL_SCANCODE_RSHIFT);
	const editor_pixel pixel = editor_pixel_of(point);
	const uint32_t province = editor_province_at(e, pixel.x, pixel.y);
	const bool paints_selected = e->tool == EDITOR_TOOL_BRUSH && (is_shift || e->uses_selected);
	editor_finish_edit(e);
	
	if (e->tool == EDITOR_TOOL_SELECT) {
		editor_pick(e, point);
		return;
	}
	
	if (paints_selected && e->province == EDITOR_NONE) {
		editor_say(e, true, "Pick a province first: right-click one on the map.");
		return;
	}
	
	if (province == MAP_NONE && !paints_selected && (e->tool == EDITOR_TOOL_MERGE || (e->is_coast_locked && (e->tool == EDITOR_TOOL_BRUSH || e->tool == EDITOR_TOOL_NEW)))) {
		editor_say(e, true, (e->tool == EDITOR_TOOL_MERGE) ? "Start on the province that should grow." : "Start on land, or turn off \"Lock the coastline\" to change where land ends.");
		return;
	}
	
	editor_begin_step(e, names[e->tool]);
	e->stroke.is_active = true;
	e->stroke.province = paints_selected ? e->province : province;
	e->stroke.country = e->country;
	e->stroke.last = point;
	e->stroke.smoothed = 0.0;
	e->path.count = 0;
	e->trail.count = 0;
	
	if (e->tool == EDITOR_TOOL_NEW) {
		const uint32_t owner = (province == MAP_NONE) ? e->country : editor_owner(e, province);
		e->stroke.province = SCENARIO_ProvinceCreate(e->scenario);
		editor_set_owner(e, e->stroke.province, owner);
	}
	
	if (e->stroke.province != MAP_NONE && e->tool != EDITOR_TOOL_SMOOTH && e->tool != EDITOR_TOOL_COUNTRY && e->tool != EDITOR_TOOL_CUT) {
		e->province = e->stroke.province;
	}
}

static void editor_continue_stroke(EDITOR* const e, const ENGINE_Vec2 point)
{
	const editor_pixel from = editor_pixel_of(e->stroke.last), to = editor_pixel_of(point);
	const double time = ENGINE_Time();
	uint32_t i = 0;
	
	switch (e->tool) {
		case (EDITOR_TOOL_BRUSH):
		case (EDITOR_TOOL_NEW): {
			editor_collect_brush(e, e->stroke.last, point);
			
			for (i = 0; i < e->pixels.count; i++) {
				const editor_pixel pixel = e->pixels.array[i];
				
				if (editor_may_paint(e, editor_province_at(e, pixel.x, pixel.y), e->stroke.province)) {
					editor_set_pixel(e, pixel.x, pixel.y, e->stroke.province);
				}
			}
		} break;
		
		case (EDITOR_TOOL_SMOOTH): {
			if (time - e->stroke.smoothed >= EDITOR_SMOOTH_TIME) {
				editor_collect_brush(e, e->stroke.last, point);
				editor_smooth(e);
				e->stroke.smoothed = time;
			}
			
			else {
				return;
			}
		} break;
		
		case (EDITOR_TOOL_MERGE):
		case (EDITOR_TOOL_COUNTRY): {
			const uint32_t first = e->path.count;
			SCENARIO_Refresh(e->scenario);
			editor_collect_line(e, from, to);
			
			for (i = first; i < e->path.count; i++) {
				const editor_pixel pixel = e->path.array[i];
				const uint32_t province = editor_province_at(e, pixel.x, pixel.y);
				
				if (e->tool == EDITOR_TOOL_MERGE) {
					editor_merge(e, pixel);
				}
				
				else if (province != MAP_NONE) {
					editor_set_owner(e, province, e->stroke.country);
				}
			}
			
			e->path.count = 0;
		} break;
		
		case (EDITOR_TOOL_CUT): {
			editor_collect_line(e, from, to);
			
			if (e->trail.count == 0 || ENGINE_Vec2Distance(e->trail.array[e->trail.count - 1u], point) * MAP_Zoom(e->scenario->map) > 2.0f) {
				EDITOR_PUSH(&e->trail, point);
			}
		} break;
		
		default: break;
	}
	
	e->stroke.last = point;
}

static void editor_finish_stroke(EDITOR* const e)
{
	const bool paints = e->tool == EDITOR_TOOL_BRUSH || e->tool == EDITOR_TOOL_NEW || e->tool == EDITOR_TOOL_SMOOTH;
	
	if (!e->stroke.is_active) {
		return;
	}
	
	e->stroke.is_active = false;
	
	if (e->tool == EDITOR_TOOL_CUT) {
		editor_cut(e);
	}
	
	if (paints && e->absorbs_crumbs) {
		editor_absorb_crumbs(e);
	}
	
	if (paints) {
		editor_report_lost_provinces(e);
	}
	
	e->path.count = 0;
	e->trail.count = 0;
	editor_end_step(e);
}

static void editor_cancel_stroke(EDITOR* const e)
{
	const uint32_t position = e->position;
	
	if (!e->stroke.is_active) {
		return;
	}
	
	e->stroke.is_active = false;
	e->path.count = 0;
	e->trail.count = 0;
	editor_end_step(e);
	
	if (e->position > position) {
		editor_undo(e);
		e->changes.count = e->steps.array[e->position].first;
		e->values.count = e->steps.array[e->position].first_value;
		e->steps.count = e->position;
	}
	
	editor_say(e, false, "Cancelled");
}

static void editor_pick(EDITOR* const e, const ENGINE_Vec2 point)
{
	const editor_pixel pixel = editor_pixel_of(point);
	const uint32_t province = editor_province_at(e, pixel.x, pixel.y);
	e->province = (province == MAP_NONE) ? EDITOR_NONE : province;
	
	if (province != MAP_NONE) {
		editor_choose_country(e, editor_owner(e, province));
		e->reveals_country = true;
	}
}

static void editor_choose_country(EDITOR* const e, const uint32_t country)
{
	editor_finish_edit(e);
	e->country = country;
	e->named_country = EDITOR_NONE;
}

static editor_pixel editor_pixel_of(const ENGINE_Vec2 point)
{
	return (editor_pixel) { .x = (int)floorf(point.x), .y = (int)floorf(point.y) };
}

static void editor_collect_line(EDITOR* const e, const editor_pixel from, const editor_pixel to)
{
	const int across = abs(to.x - from.x), down = abs(to.y - from.y);
	const int steps = (across > down) ? across : down;
	int i = 0;
	
	for (i = 0; i <= steps; i++) {
		const float part = (steps > 0) ? ((float)i / (float)steps) : 0.0f;
		const editor_pixel pixel = {
			.x = (int)lroundf(ENGINE_Lerp((float)from.x, (float)to.x, part)),
			.y = (int)lroundf(ENGINE_Lerp((float)from.y, (float)to.y, part)),
		};
		const editor_pixel* const last = (e->path.count > 0) ? &e->path.array[e->path.count - 1u] : nullptr;
		
		if (last == nullptr || last->x != pixel.x || last->y != pixel.y) {
			EDITOR_PUSH(&e->path, pixel);
		}
	}
}

static void editor_collect_brush(EDITOR* const e, const ENGINE_Vec2 from, const ENGINE_Vec2 to)
{
	const editor_pixel a = editor_pixel_of(from), b = editor_pixel_of(to);
	const float radius = (float)e->brush_size * 0.5f;
	const int reach = e->brush_size / 2 + 1;
	const float dx = (float)(b.x - a.x), dy = (float)(b.y - a.y);
	const float length = dx * dx + dy * dy;
	uint32_t width = 0, height = 0;
	int x = 0, y = 0, left = 0, top = 0, right = 0, bottom = 0;
	MAP_Size(e->scenario->map, &width, &height);
	left = ((a.x < b.x) ? a.x : b.x) - reach;
	top = ((a.y < b.y) ? a.y : b.y) - reach;
	right = ((a.x > b.x) ? a.x : b.x) + reach;
	bottom = ((a.y > b.y) ? a.y : b.y) + reach;
	left = (left < 0) ? 0 : left;
	top = (top < 0) ? 0 : top;
	right = (right >= (int)width) ? ((int)width - 1) : right;
	bottom = (bottom >= (int)height) ? ((int)height - 1) : bottom;
	e->pixels.count = 0;
	
	for (y = top; y <= bottom; y++) {
		for (x = left; x <= right; x++) {
			const float px = (float)(x - a.x), py = (float)(y - a.y);
			const float part = (length > 0.0f) ? ENGINE_Clamp((px * dx + py * dy) / length, 0.0f, 1.0f) : 0.0f;
			const float off_x = px - dx * part, off_y = py - dy * part;
			
			if (off_x * off_x + off_y * off_y <= radius * radius) {
				EDITOR_PUSH(&e->pixels, (editor_pixel) { .x = x, .y = y });
			}
		}
	}
}

static void editor_smooth(EDITOR* const e)
{
	uint32_t i = 0;
	e->labels.count = 0;
	
	for (i = 0; i < e->pixels.count; i++) {
		const editor_pixel pixel = e->pixels.array[i];
		EDITOR_PUSH(&e->labels, editor_smoothed(e, pixel, editor_province_at(e, pixel.x, pixel.y)));
	}
	
	for (i = 0; i < e->pixels.count; i++) {
		editor_set_pixel(e, e->pixels.array[i].x, e->pixels.array[i].y, e->labels.array[i]);
	}
}

static uint32_t editor_smoothed(const EDITOR* const e, const editor_pixel pixel, const uint32_t before)
{
	uint32_t provinces[EDITOR_SMOOTH_WINDOW] = { 0 };
	uint32_t votes[EDITOR_SMOOTH_WINDOW] = { 0 };
	uint32_t count = 0, best = before, best_votes = 0, own_votes = 0, i = 0;
	int dx = 0, dy = 0;
	
	for (dy = -2; dy <= 2; dy++) {
		for (dx = -2; dx <= 2; dx++) {
			const uint32_t province = editor_province_at(e, pixel.x + dx, pixel.y + dy);
			i = 0;
			
			while (i < count && provinces[i] != province) {
				i++;
			}
			
			provinces[i] = province;
			votes[i]++;
			count = (i == count) ? (count + 1u) : count;
		}
	}
	
	for (i = 0; i < count; i++) {
		own_votes = (provinces[i] == before) ? votes[i] : own_votes;
		
		if (votes[i] > best_votes && (provinces[i] == before || editor_may_paint(e, before, provinces[i]))) {
			best = provinces[i];
			best_votes = votes[i];
		}
	}
	
	return (best_votes > own_votes) ? best : before;
}

static void editor_merge(EDITOR* const e, const editor_pixel pixel)
{
	const uint32_t province = editor_province_at(e, pixel.x, pixel.y);
	MAP_Box box = { .left = 0 };
	uint32_t i = 0;
	int x = 0, y = 0;
	
	if (province == MAP_NONE || !editor_may_paint(e, province, e->stroke.province)) {
		return;
	}
	
	if (e->merges_pieces) {
		editor_collect_piece(e, pixel, EDITOR_NONE);
		
		for (i = 0; i < e->pixels.count; i++) {
			editor_set_pixel(e, e->pixels.array[i].x, e->pixels.array[i].y, e->stroke.province);
		}
		
		return;
	}
	
	box = MAP_ProvinceGet(e->scenario->map, province)->box;
	
	for (y = (int)box.top; y < (int)box.bottom; y++) {
		for (x = (int)box.left; x < (int)box.right; x++) {
			if (editor_province_at(e, x, y) == province) {
				editor_set_pixel(e, x, y, e->stroke.province);
			}
		}
	}
}

static void editor_collect_piece(EDITOR* const e, const editor_pixel start, const uint32_t limit)
{
	const uint32_t province = editor_province_at(e, start.x, start.y);
	const MAP_Box box = MAP_ProvinceGet(e->scenario->map, province)->box;
	const uint32_t width = box.right - box.left;
	uint32_t i = 0, side = 0;
	e->pixels.count = 0;
	e->labels.count = (limit == EDITOR_NONE) ? (width * (box.bottom - box.top)) : 0u;
	e->labels.array = (uint32_t*)editor_reserved(e->labels.array, e->labels.count, &e->labels.capacity, sizeof(uint32_t));
	memset(e->labels.array, 0, e->labels.count * sizeof(uint32_t));
	EDITOR_PUSH(&e->pixels, start);
	
	if (limit == EDITOR_NONE) {
		e->labels.array[((uint32_t)start.y - box.top) * width + (uint32_t)start.x - box.left] = 1u;
	}
	
	for (i = 0; i < e->pixels.count && e->pixels.count <= limit; i++) {
		const editor_pixel pixel = e->pixels.array[i];
		
		for (side = 0; side < 4u; side++) {
			const editor_pixel next = { .x = pixel.x + editor_side_x[side], .y = pixel.y + editor_side_y[side] };
			bool is_known = editor_province_at(e, next.x, next.y) != province;
			
			if (!is_known && limit == EDITOR_NONE) {
				uint32_t* const mark = &e->labels.array[((uint32_t)next.y - box.top) * width + (uint32_t)next.x - box.left];
				is_known = *mark != 0;
				*mark = 1u;
			}
			
			else if (!is_known) {
				uint32_t k = 0;
				
				for (k = 0; k < e->pixels.count && !is_known; k++) {
					is_known = e->pixels.array[k].x == next.x && e->pixels.array[k].y == next.y;
				}
			}
			
			if (!is_known) {
				EDITOR_PUSH(&e->pixels, next);
			}
		}
	}
}

static void editor_cut(EDITOR* const e)
{
	const uint32_t province = editor_cut_target(e);
	const uint32_t owner = editor_owner(e, province);
	MAP_Box box = { .left = 0 };
	uint32_t width = 0, i = 0, side = 0, sides = 0, largest = 0, largest_size = 0, made = 0;
	bool is_waiting = true;
	uint32_t provinces[EDITOR_SMOOTH_WINDOW] = { 0 };
	
	if (province == MAP_NONE) {
		editor_say(e, true, "Draw the cut across a province.");
		return;
	}
	
	editor_extend_cut(e, province);
	box = MAP_ProvinceGet(e->scenario->map, province)->box;
	width = box.right - box.left;
	e->labels.count = width * (box.bottom - box.top);
	e->labels.array = (uint32_t*)editor_reserved(e->labels.array, e->labels.count, &e->labels.capacity, sizeof(uint32_t));
	memset(e->labels.array, 0, e->labels.count * sizeof(uint32_t));
	
	for (i = 0; i < e->path.count; i++) {
		const editor_pixel pixel = e->path.array[i];
		
		if (editor_province_at(e, pixel.x, pixel.y) == province) {
			e->labels.array[((uint32_t)pixel.y - box.top) * width + (uint32_t)pixel.x - box.left] = EDITOR_NONE;
		}
	}
	
	for (i = 0; i < e->path.count * 4u && sides + 1u < EDITOR_SMOOTH_WINDOW; i++) {
		const editor_pixel pixel = e->path.array[i / 4u];
		const editor_pixel next = { .x = pixel.x + editor_side_x[i % 4u], .y = pixel.y + editor_side_y[i % 4u] };
		
		if (editor_province_at(e, pixel.x, pixel.y) == province && editor_province_at(e, next.x, next.y) == province) {
			const uint32_t size = editor_label_side(e, next, sides + 1u, box);
			sides += (size > 0) ? 1u : 0u;
			provinces[sides] = (size > 0) ? ((size >= EDITOR_CUT_SIZE) ? EDITOR_NONE : province) : provinces[sides];
			largest = (size > largest_size) ? sides : largest;
			largest_size = (size > largest_size) ? size : largest_size;
		}
	}
	
	provinces[largest] = province;
	
	for (i = 1; i <= sides; i++) {
		if (provinces[i] == EDITOR_NONE) {
			provinces[i] = SCENARIO_ProvinceCreate(e->scenario);
			editor_set_owner(e, provinces[i], owner);
			e->province = provinces[i];
			made++;
		}
	}
	
	if (made == 0) {
		editor_say(e, true, "Nothing was cut: the line has to cross the province from one side to the other.");
		return;
	}
	
	while (is_waiting) {
		is_waiting = false;
		
		for (i = 0; i < e->path.count; i++) {
			const editor_pixel pixel = e->path.array[i];
			uint32_t* mark = nullptr;
			
			if (editor_province_at(e, pixel.x, pixel.y) != province) {
				continue;
			}
			
			mark = &e->labels.array[((uint32_t)pixel.y - box.top) * width + (uint32_t)pixel.x - box.left];
			
			for (side = 0; side < 4u && *mark == EDITOR_NONE; side++) {
				const editor_pixel next = { .x = pixel.x + editor_side_x[side], .y = pixel.y + editor_side_y[side] };
				
				if (editor_province_at(e, next.x, next.y) == province) {
					const uint32_t label = e->labels.array[((uint32_t)next.y - box.top) * width + (uint32_t)next.x - box.left];
					
					if (label != 0 && label != EDITOR_NONE) {
						*mark = label;
						is_waiting = true;
					}
				}
			}
		}
	}
	
	for (i = 0; i < e->labels.count; i++) {
		const uint32_t label = e->labels.array[i];
		
		if (label != 0 && label != EDITOR_NONE) {
			editor_set_pixel(e, (int)(box.left + i % width), (int)(box.top + i / width), provinces[label]);
		}
	}
	
	editor_say(e, false, (made == 1) ? "Cut off 1 new province" : "Cut off %u new provinces", made);
}

static uint32_t editor_cut_target(const EDITOR* const e)
{
	uint32_t best = MAP_NONE, best_count = 0, i = 0, k = 0;
	
	for (i = 0; i < e->path.count; i++) {
		const uint32_t province = editor_province_at(e, e->path.array[i].x, e->path.array[i].y);
		const bool is_seen = i > 0 && editor_province_at(e, e->path.array[i - 1u].x, e->path.array[i - 1u].y) == province;
		uint32_t count = 0;
		
		if (province == MAP_NONE || province == best || is_seen) {
			continue;
		}
		
		for (k = 0; k < e->path.count; k++) {
			count += (editor_province_at(e, e->path.array[k].x, e->path.array[k].y) == province) ? 1u : 0u;
		}
		
		if (count > best_count) {
			best = province;
			best_count = count;
		}
	}
	
	return best;
}

static void editor_extend_cut(EDITOR* const e, const uint32_t province)
{
	const uint32_t count = e->path.count;
	const uint32_t back = (count > 8u) ? 8u : (count - 1u);
	const float reach = 12.0f + (float)count * 0.35f;
	uint32_t end = 0;
	
	for (end = 0; end < 2u && back > 0; end++) {
		const editor_pixel tip = (end == 0) ? e->path.array[count - 1u] : e->path.array[0];
		const editor_pixel tail = (end == 0) ? e->path.array[count - 1u - back] : e->path.array[back];
		const ENGINE_Vec2 along = ENGINE_Vec2Normalize((ENGINE_Vec2) { .x = (float)(tip.x - tail.x), .y = (float)(tip.y - tail.y) });
		float walked = 0.0f;
		
		while (walked < reach) {
			const editor_pixel pixel = { .x = tip.x + (int)lroundf(along.x * walked), .y = tip.y + (int)lroundf(along.y * walked) };
			
			if (editor_province_at(e, pixel.x, pixel.y) != province) {
				break;
			}
			
			EDITOR_PUSH(&e->path, pixel);
			walked += 0.5f;
		}
	}
}

static uint32_t editor_label_side(EDITOR* const e, const editor_pixel start, const uint32_t label, const MAP_Box box)
{
	const uint32_t province = editor_province_at(e, start.x, start.y), width = box.right - box.left;
	uint32_t i = 0, side = 0;
	
	if (e->labels.array[((uint32_t)start.y - box.top) * width + (uint32_t)start.x - box.left] != 0) {
		return 0;
	}
	
	e->pixels.count = 0;
	e->labels.array[((uint32_t)start.y - box.top) * width + (uint32_t)start.x - box.left] = label;
	EDITOR_PUSH(&e->pixels, start);
	
	for (i = 0; i < e->pixels.count; i++) {
		const editor_pixel pixel = e->pixels.array[i];
		
		for (side = 0; side < 4u; side++) {
			const editor_pixel next = { .x = pixel.x + editor_side_x[side], .y = pixel.y + editor_side_y[side] };
			
			if (editor_province_at(e, next.x, next.y) == province) {
				uint32_t* const mark = &e->labels.array[((uint32_t)next.y - box.top) * width + (uint32_t)next.x - box.left];
				
				if (*mark == 0) {
					*mark = label;
					EDITOR_PUSH(&e->pixels, next);
				}
			}
		}
	}
	
	return e->pixels.count;
}

static void editor_absorb_crumbs(EDITOR* const e)
{
	const uint32_t first = e->steps.array[e->steps.count - 1u].first, last = e->changes.count;
	uint32_t width = 0, height = 0, i = 0, side = 0;
	MAP_Size(e->scenario->map, &width, &height);
	SCENARIO_Refresh(e->scenario);
	e->large_piece = EDITOR_NONE;
	
	for (i = first; i < last; i++) {
		const editor_change change = e->changes.array[i];
		const editor_pixel pixel = { .x = (int)(change.target % width), .y = (int)(change.target / width) };
		
		for (side = 0; side < 4u && change.kind == EDITOR_CHANGE_PIXEL; side++) {
			const editor_pixel next = { .x = pixel.x + editor_side_x[side], .y = pixel.y + editor_side_y[side] };
			const uint32_t painted = editor_province_at(e, pixel.x, pixel.y), other = editor_province_at(e, next.x, next.y);
			
			if (painted != MAP_NONE && other != MAP_NONE && other != painted && editor_may_paint(e, other, painted)) {
				editor_absorb_crumb(e, next, painted);
			}
		}
	}
	
	SCENARIO_Refresh(e->scenario);
}

static void editor_absorb_crumb(EDITOR* const e, const editor_pixel start, const uint32_t painted)
{
	const uint32_t province = editor_province_at(e, start.x, start.y);
	const uint32_t area = MAP_ProvinceGet(e->scenario->map, province)->area;
	uint32_t i = 0;
	
	if (MAP_ProvinceGet(e->scenario->map, province)->piece_count < 2u) {
		return;
	}
	
	for (i = 0; i < e->pixels.count && e->large_piece == province; i++) {
		if (e->pixels.array[i].x == start.x && e->pixels.array[i].y == start.y) {
			return;
		}
	}
	
	editor_collect_piece(e, start, EDITOR_CRUMB_SIZE);
	e->large_piece = (e->pixels.count > EDITOR_CRUMB_SIZE || e->pixels.count * 2u >= area) ? province : EDITOR_NONE;
	
	if (e->large_piece != EDITOR_NONE) {
		return;
	}
	
	for (i = 0; i < e->pixels.count; i++) {
		editor_set_pixel(e, e->pixels.array[i].x, e->pixels.array[i].y, painted);
	}
	
	SCENARIO_Refresh(e->scenario);
}

static void editor_report_lost_provinces(EDITOR* const e)
{
	const uint32_t first = e->steps.array[e->steps.count - 1u].first;
	uint32_t lost = 0, last = MAP_NONE, i = 0;
	SCENARIO_Refresh(e->scenario);
	
	for (i = first; i < e->changes.count; i++) {
		const editor_change change = e->changes.array[i];
		const bool is_new = change.kind == EDITOR_CHANGE_PIXEL && change.before != MAP_NONE && change.before != last;
		
		if (is_new && MAP_ProvinceGet(e->scenario->map, change.before)->area == 0) {
			last = change.before;
			lost++;
		}
	}
	
	if (lost > 0) {
		editor_say(e, true, "A province was painted over completely. Ctrl+Z brings it back.");
	}
}

static void editor_highlight(EDITOR* const e, const ENGINE_Vec2 point, const bool has_mouse)
{
	MAP* const map = e->scenario->map;
	const editor_pixel pixel = editor_pixel_of(point);
	const uint32_t pointed = has_mouse ? editor_province_at(e, pixel.x, pixel.y) : MAP_NONE;
	const bool has_pointed_tint = e->tool != EDITOR_TOOL_SMOOTH && (e->tool != EDITOR_TOOL_SELECT || e->view->mode != VIEW_PROVINCES);
	uint32_t i = 0;
	
	for (i = 0; i < MAP_ProvinceCount(map) && e->listed != EDITOR_NONE; i++) {
		if (editor_owner(e, i) == e->listed) {
			MAP_ProvinceHighlight(map, i, EDITOR_COLOR_LISTED);
		}
	}
	
	if (e->tool == EDITOR_TOOL_SELECT) {
		VIEW_HighlightHovered(e->view, map);
	}
	
	if (pointed != MAP_NONE && !e->stroke.is_active && e->tool != EDITOR_TOOL_SMOOTH) {
		MAP_ProvinceHighlightBorder(map, pointed, EDITOR_COLOR_POINTED);
	}
	
	if (pointed != MAP_NONE && !e->stroke.is_active && has_pointed_tint) {
		MAP_ProvinceHighlight(map, pointed, EDITOR_COLOR_POINTED_TINT);
	}
	
	if (e->province != EDITOR_NONE && e->tool != EDITOR_TOOL_COUNTRY) {
		MAP_ProvinceHighlightBorder(map, e->province, EDITOR_COLOR_SELECTED);
	}
	
	if (e->province != EDITOR_NONE && e->tool != EDITOR_TOOL_COUNTRY && e->view->mode != VIEW_PROVINCES) {
		MAP_ProvinceHighlight(map, e->province, EDITOR_COLOR_SELECTED_TINT);
	}
	
	if (e->stroke.is_active && e->tool == EDITOR_TOOL_CUT) {
		const uint32_t target = editor_cut_target(e);
		
		if (target != MAP_NONE) {
			MAP_ProvinceHighlightBorder(map, target, EDITOR_COLOR_POINTED);
		}
	}
	
	if (has_mouse) {
		editor_draw_tool(e, point);
	}
}

static void editor_draw_tool(EDITOR* const e, const ENGINE_Vec2 point)
{
	const MAP* const map = e->scenario->map;
	const editor_pixel pixel = editor_pixel_of(point);
	const ENGINE_Vec2 center = MAP_ToScreen(map, (ENGINE_Vec2) { .x = (float)pixel.x + 0.5f, .y = (float)pixel.y + 0.5f });
	const float radius = fmaxf((float)e->brush_size * 0.5f * MAP_Zoom(map), 3.0f);
	const bool has_brush = e->tool == EDITOR_TOOL_BRUSH || e->tool == EDITOR_TOOL_NEW || e->tool == EDITOR_TOOL_SMOOTH;
	uint32_t i = 0;
	
	if (has_brush) {
		UI_BackgroundCircle(e->ui, center, radius + 1.0f, 3.0f, EDITOR_COLOR_SHADE);
		UI_BackgroundCircle(e->ui, center, radius + 1.0f, 1.5f, (e->tool == EDITOR_TOOL_NEW) ? EDITOR_COLOR_SELECTED : EDITOR_COLOR_POINTED);
	}
	
	for (i = 1; i < e->trail.count; i++) {
		const ENGINE_Vec2 from = MAP_ToScreen(map, e->trail.array[i - 1u]), to = MAP_ToScreen(map, e->trail.array[i]);
		UI_BackgroundLine(e->ui, from, to, 3.5f, EDITOR_COLOR_SHADE);
		UI_BackgroundLine(e->ui, from, to, 2.0f, EDITOR_COLOR_POINTED);
	}
}

static void editor_focus_province(EDITOR* const e, const uint32_t province)
{
	const MAP_Province* const place = MAP_ProvinceGet(e->scenario->map, province);
	
	if (place->area > 0) {
		editor_focus_box(e, place->box);
	}
}

static void editor_focus_country(EDITOR* const e, const uint32_t country)
{
	MAP_Box box = { .left = UINT32_MAX, .top = UINT32_MAX };
	uint32_t i = 0;
	
	for (i = 0; i < MAP_ProvinceCount(e->scenario->map); i++) {
		const MAP_Province* const place = MAP_ProvinceGet(e->scenario->map, i);
		
		if (editor_owner(e, i) == country && place->area > 0) {
			box.left = (place->box.left < box.left) ? place->box.left : box.left;
			box.top = (place->box.top < box.top) ? place->box.top : box.top;
			box.right = (place->box.right > box.right) ? place->box.right : box.right;
			box.bottom = (place->box.bottom > box.bottom) ? place->box.bottom : box.bottom;
		}
	}
	
	if (box.right > 0) {
		editor_focus_box(e, box);
	}
}

static void editor_focus_box(EDITOR* const e, const MAP_Box box)
{
	const ENGINE_Vec2 window = ENGINE_WindowSize(e->engine);
	const float across = window.x * 0.5f / (float)(box.right - box.left), down = window.y * 0.5f / (float)(box.bottom - box.top);
	const ENGINE_Vec2 middle = { .x = (float)(box.left + box.right) * 0.5f, .y = (float)(box.top + box.bottom) * 0.5f };
	MAP_Focus(e->scenario->map, middle, fminf(fminf(across, down), 12.0f));
}

static uint32_t editor_create_country(EDITOR* const e)
{
	const uint32_t number = e->scenario->world->countries.count;
	const float hue = (float)number * 0.61803399f;
	const float turn = (hue - floorf(hue)) * 6.0f;
	WORLD_Country country = { .name = "New country" };
	uint32_t created = 0;
	country.color = ENGINE_COLOR_RGBA(
		90.0f + 120.0f * ENGINE_Clamp(fabsf(turn - 3.0f) - 1.0f, 0.0f, 1.0f),
		90.0f + 120.0f * ENGINE_Clamp(2.0f - fabsf(turn - 2.0f), 0.0f, 1.0f),
		90.0f + 120.0f * ENGINE_Clamp(2.0f - fabsf(turn - 4.0f), 0.0f, 1.0f),
		255
	);
	country.color.r = roundf(country.color.r * 255.0f) / 255.0f;
	country.color.g = roundf(country.color.g * 255.0f) / 255.0f;
	country.color.b = roundf(country.color.b * 255.0f) / 255.0f;
	editor_finish_edit(e);
	created = WORLD_CountryCreate(e->scenario->world, (WORLD_Country) { .color = country.color });
	editor_begin_step(e, "new country");
	editor_set_country(e, created, e->scenario->world->countries.array[created], country);
	editor_end_step(e);
	return created;
}

static void editor_delete_country(EDITOR* const e, const uint32_t country)
{
	WORLD_Country before = { .name = "" };
	uint32_t i = 0;
	editor_finish_edit(e);
	before = e->scenario->world->countries.array[country];
	editor_begin_step(e, "delete country");
	
	for (i = 0; i < MAP_ProvinceCount(e->scenario->map); i++) {
		if (editor_owner(e, i) == country) {
			editor_set_owner(e, i, WORLD_NONE);
		}
	}
	
	editor_set_country(e, country, before, (WORLD_Country) { .color = before.color });
	editor_end_step(e);
	editor_choose_country(e, WORLD_NONE);
	editor_say(e, false, "Deleted %s. Ctrl+Z brings it back.", before.name);
}

static void editor_count_countries(EDITOR* const e)
{
	const WORLD* const world = e->scenario->world;
	uint32_t i = 0, kept = 0;
	e->totals.array = (editor_total*)editor_reserved(e->totals.array, world->countries.count + 1u, &e->totals.capacity, sizeof(editor_total));
	
	for (i = 0; i <= world->countries.count; i++) {
		e->totals.array[i] = (editor_total) { .country = (i < world->countries.count) ? i : WORLD_NONE };
	}
	
	for (i = 0; i < world->provinces.count; i++) {
		const uint32_t owner = world->provinces.array[i].owner;
		
		if (MAP_ProvinceGet(e->scenario->map, i)->area > 0) {
			editor_total* const total = &e->totals.array[(owner == WORLD_NONE) ? world->countries.count : owner];
			total->provinces++;
			total->people += world->provinces.array[i].population;
		}
	}
	
	for (i = 0; i <= world->countries.count; i++) {
		if (i == world->countries.count || WORLD_CountryExists(world, i)) {
			e->totals.array[kept] = e->totals.array[i];
			kept++;
		}
	}
	
	e->totals.count = kept;
	e->country = (e->country == WORLD_NONE || WORLD_CountryExists(world, e->country)) ? e->country : WORLD_NONE;
}

static int editor_compare_names(const void* const a, const void* const b)
{
	const char* const x = *(const char* const*)a;
	const char* const y = *(const char* const*)b;
	const int order = SDL_strcasecmp(x, y);
	return (order != 0) ? order : (x > y) - (x < y);
}

static int editor_compare_provinces(const void* const a, const void* const b)
{
	const editor_total* const x = (const editor_total*)a;
	const editor_total* const y = (const editor_total*)b;
	return (x->provinces != y->provinces) ? ((x->provinces < y->provinces) - (x->provinces > y->provinces)) : ((x->country > y->country) - (x->country < y->country));
}

static int editor_compare_people(const void* const a, const void* const b)
{
	const editor_total* const x = (const editor_total*)a;
	const editor_total* const y = (const editor_total*)b;
	return (x->people != y->people) ? ((x->people < y->people) - (x->people > y->people)) : ((x->country > y->country) - (x->country < y->country));
}

static void editor_find_problems(EDITOR* const e)
{
	const uint32_t count = MAP_ProvinceCount(e->scenario->map);
	uint32_t problem = 0, i = 0;
	
	if (e->problems.revision == e->revision || e->stroke.is_active) {
		return;
	}
	
	e->problems.revision = e->revision;
	
	for (problem = 0; problem < EDITOR_PROBLEM_COUNT; problem++) {
		e->problems.counts[problem] = 0;
		
		for (i = 0; i < count; i++) {
			e->problems.counts[problem] += editor_is_problem(e, (editor_problem)problem, i) ? 1u : 0u;
		}
	}
}

static bool editor_is_problem(const EDITOR* const e, const editor_problem problem, const uint32_t province)
{
	const MAP_Province* const place = MAP_ProvinceGet(e->scenario->map, province);
	
	switch (problem) {
		case (EDITOR_PROBLEM_TINY): {
			return place->area > 0 && place->area < EDITOR_TINY_AREA;
		} break;
		
		case (EDITOR_PROBLEM_SCATTERED): {
			return place->piece_count > 1u && !place->coastal;
		} break;
		
		default: return place->area > 0 && editor_owner(e, province) == WORLD_NONE;
	}
}

static void editor_visit_problem(EDITOR* const e, const editor_problem problem)
{
	const uint32_t count = MAP_ProvinceCount(e->scenario->map);
	uint32_t i = 0;
	
	for (i = 1; i <= count; i++) {
		const uint32_t province = (e->problems.last[problem] + i) % count;
		
		if (editor_is_problem(e, problem, province)) {
			e->problems.last[problem] = province;
			e->province = province;
			editor_focus_province(e, province);
			return;
		}
	}
}

static void editor_format_people(char* const out_text, const size_t size, const uint64_t people)
{
	if (people >= 10'000'000u) {
		snprintf(out_text, size, "%.0f million", (double)people / 1e6);
	}
	
	else if (people >= 1'000'000u) {
		snprintf(out_text, size, "%.1f million", (double)people / 1e6);
	}
	
	else if (people >= 1000u) {
		snprintf(out_text, size, "%u,%03u", (uint32_t)(people / 1000u), (uint32_t)(people % 1000u));
	}
	
	else {
		snprintf(out_text, size, "%u", (uint32_t)people);
	}
}

static void editor_show_tools(EDITOR* const e)
{
	static constexpr char labels[EDITOR_TOOL_COUNT][EDITOR_NAME_SIZE] = { "Select", "Brush", "New", "Merge", "Cut", "Smooth", "Assign" };
	static constexpr char keys[EDITOR_TOOL_COUNT][2] = { "V", "B", "N", "M", "X", "S", "C" };
	static constexpr char hints[EDITOR_TOOL_COUNT][256] = {
		"Click a province to see its details.",
		"Drag from inside a province to push its border outwards. Hold Shift to paint with the selected province instead.",
		"Paint a brand new province. It belongs to the country you start in.",
		"Drag from one province over others to join them all into it.",
		"Draw a line across a province to split it in two.",
		"Rub over jagged borders to even them out.",
		"Paint provinces with the country chosen in the Countries window.",
	};
	uint32_t i = 0;
	
	for (i = 0; i < EDITOR_TOOL_COUNT; i++) {
		if (i % 2u == 0) {
			UI_Columns(e->ui, 2);
		}
		
		if (UI_Choice(e->ui, labels[i], keys[i], e->tool == (editor_tool)i)) {
			editor_finish_stroke(e);
			e->tool = (editor_tool)i;
			e->view->mode = (e->tool == EDITOR_TOOL_COUNTRY) ? VIEW_COUNTRIES : e->view->mode;
		}
		
		UI_Tooltip(e->ui, "%s", hints[i]);
	}
	
	UI_Columns(e->ui, 2);
	
	if (UI_Button(e->ui, "Undo", e->position > 0)) {
		editor_undo(e);
	}
	
	if (e->position > 0) {
		UI_Tooltip(e->ui, "Undo: %s  (Ctrl+Z)", e->steps.array[e->position - 1u].name);
	}
	
	if (UI_Button(e->ui, "Redo", e->position < e->steps.count)) {
		editor_redo(e);
	}
	
	if (e->position < e->steps.count) {
		UI_Tooltip(e->ui, "Redo: %s  (Ctrl+Y)", e->steps.array[e->position].name);
	}
}

static void editor_show_options(EDITOR* const e)
{
	static constexpr uint32_t blanks[EDITOR_TOOL_COUNT] = { 4, 0, 1, 3, 4, 1, 3 };
	const bool has_brush = e->tool == EDITOR_TOOL_BRUSH || e->tool == EDITOR_TOOL_NEW || e->tool == EDITOR_TOOL_SMOOTH;
	uint32_t i = 0;
	
	if (!UI_Section(e->ui, "Tool options", true)) {
		return;
	}
	
	if (has_brush) {
		(void)UI_Slider(e->ui, "Brush size", &e->brush_size, 1, EDITOR_BRUSH_MAXIMUM);
		UI_Tooltip(e->ui, "In map pixels. Also [ and ], or Ctrl + scroll.");
	}
	
	if (e->tool == EDITOR_TOOL_BRUSH) {
		(void)UI_Checkbox(e->ui, "Paint with the selected province", &e->uses_selected);
		UI_Tooltip(e->ui, "Off: the brush grows whichever province you start on. On: it always paints the selected one, like holding Shift.");
	}
	
	if (e->tool == EDITOR_TOOL_MERGE) {
		(void)UI_Checkbox(e->ui, "Only the piece under the cursor", &e->merges_pieces);
		UI_Tooltip(e->ui, "Joins single islands or detached pieces instead of whole provinces.");
	}
	
	if (e->tool == EDITOR_TOOL_SELECT || e->tool == EDITOR_TOOL_CUT) {
		UI_TextFaint(e->ui, "This tool has no options.");
	}
	
	if (e->tool == EDITOR_TOOL_COUNTRY) {
		const bool has_country = e->country != WORLD_NONE;
		const WORLD_Country* const country = has_country ? &e->scenario->world->countries.array[e->country] : nullptr;
		UI_Swatch(e->ui, has_country ? country->color : ENGINE_COLOR_BLACK, "%s", has_country ? country->name : "Nobody");
		UI_TextFaint(e->ui, "Right-click picks a country.");
	}
	
	if (has_brush || e->tool == EDITOR_TOOL_MERGE) {
		(void)UI_Checkbox(e->ui, "Keep country borders", &e->is_country_locked);
		UI_Tooltip(e->ui, "Only changes borders between provinces of the same country.");
	}
	
	if (has_brush) {
		(void)UI_Checkbox(e->ui, "Lock the coastline", &e->is_coast_locked);
		UI_Tooltip(e->ui, "Land stays land and sea stays sea. Turn it off to paint new land or, starting at sea, to erase land. New land has no people.");
		(void)UI_Checkbox(e->ui, "Clean up cut-off crumbs", &e->absorbs_crumbs);
		UI_Tooltip(e->ui, "When a stroke cuts a small piece off a neighbor, the piece joins the province next to it.");
	}
	
	for (i = 0; i < blanks[e->tool]; i++) {
		UI_Blank(e->ui);
	}
	
	UI_Gap(e->ui);
}

static void editor_show_view(EDITOR* const e)
{
	static constexpr char labels[VIEW_MODE_COUNT][EDITOR_NAME_SIZE] = { "Provinces", "Countries", "People" };
	static constexpr char keys[VIEW_MODE_COUNT][2] = { "", "", "" };
	uint32_t i = 0;
	
	if (!UI_Section(e->ui, "View", true)) {
		return;
	}
	
	UI_Columns(e->ui, VIEW_MODE_COUNT);
	
	for (i = 0; i < VIEW_MODE_COUNT; i++) {
		if (UI_Choice(e->ui, labels[i], keys[i], e->view->mode == (VIEW_Mode)i)) {
			e->view->mode = (VIEW_Mode)i;
		}
		
		UI_Tooltip(e->ui, "Key %u", i + 1u);
	}
	
	(void)UI_Checkbox(e->ui, "Country names", &e->view->has_names);
	UI_Gap(e->ui);
}

static void editor_show_problems(EDITOR* const e)
{
	static constexpr char labels[EDITOR_PROBLEM_COUNT][EDITOR_NAME_SIZE] = { "Tiny provinces", "Scattered provinces", "Without a country" };
	static constexpr char hints[EDITOR_PROBLEM_COUNT][256] = {
		"Provinces smaller than 14 pixels. Click to visit the next one.",
		"Inland provinces in more than one piece. Click to visit the next one.",
		"Provinces that belong to nobody. Click to visit the next one.",
	};
	uint32_t i = 0;
	
	if (!UI_Section(e->ui, "Check the map", false)) {
		return;
	}
	
	editor_find_problems(e);
	
	for (i = 0; i < EDITOR_PROBLEM_COUNT; i++) {
		char count[EDITOR_NAME_SIZE] = { 0 };
		snprintf(count, sizeof(count), "%u", e->problems.counts[i]);
		
		if (UI_Choice(e->ui, labels[i], count, false)) {
			editor_visit_problem(e, (editor_problem)i);
		}
		
		UI_Tooltip(e->ui, "%s", hints[i]);
	}
	
	UI_Gap(e->ui);
}

static void editor_show_files(EDITOR* const e)
{
	const bool is_unsaved = editor_has_unsaved(e);
	const bool is_confirming = ENGINE_Time() - e->revert_asked_at < EDITOR_CONFIRM_TIME;
	uint32_t i = 0;
	
	if (!UI_Section(e->ui, "Files", true)) {
		return;
	}
	
	UI_TextColored(e->ui, is_unsaved ? EDITOR_COLOR_WARNING : EDITOR_COLOR_GOOD, "%s", (e->save != nullptr && e->saving.is_main) ? "Saving..." : is_unsaved ? "Unsaved changes" : "All changes saved");
	UI_Columns(e->ui, 2);
	
	if (UI_Button(e->ui, "Save", is_unsaved)) {
		editor_finish_edit(e);
		editor_request_save(e, "", true, false);
	}
	
	UI_Tooltip(e->ui, "Makes this the map the game loads (Ctrl+S). The files are %s and %s.", (e->target_count > 0) ? e->targets[0].provinces : "", (e->target_count > 0) ? e->targets[0].countries : "");
	
	if (UI_Button(e->ui, is_confirming ? "Really reload?" : "Reload", e->target_count > 0)) {
		if (is_unsaved && !is_confirming) {
			e->revert_asked_at = ENGINE_Time();
		}
		
		else {
			e->revert_asked_at = -EDITOR_CONFIRM_TIME;
			editor_load(e, e->targets[0], "the last save", true);
			return;
		}
	}
	
	UI_Tooltip(e->ui, "Goes back to the last save.");
	
	if (!UI_Section(e->ui, "Copies", false)) {
		return;
	}
	
	UI_Columns(e->ui, 2);
	(void)UI_Input(e->ui, "#copy", "Copy name", e->copy_name, sizeof(e->copy_name));
	
	if (UI_Button(e->ui, "Save a copy", e->copy_name[0] != '\0')) {
		editor_finish_edit(e);
		editor_clean_name(e->copy_name, true);
		
		if (e->copy_name[0] != '\0') {
			editor_request_save(e, e->copy_name, false, false);
		}
	}
	
	UI_Tooltip(e->ui, "Copies are kept in %s and don't change the game's map.", e->copies);
	
	for (i = 0; i < e->saved_copies.count; i++) {
		const bool is_chosen = e->chosen_copy == i;
		
		if (UI_Choice(e->ui, e->saved_copies.array[i], is_chosen ? "load?" : "", is_chosen)) {
			if (is_chosen) {
				char name[EDITOR_NAME_SIZE] = { 0 };
				snprintf(name, sizeof(name), "%s", e->saved_copies.array[i]);
				e->chosen_copy = EDITOR_NONE;
				editor_load(e, editor_copy_files(e, name), name, false);
				return;
			}
			
			e->chosen_copy = i;
		}
		
		UI_Tooltip(e->ui, "Click twice to load this copy. It becomes the game's map when you save.");
	}
	
	UI_Gap(e->ui);
}

static void editor_show_province(EDITOR* const e)
{
	const WORLD* const world = e->scenario->world;
	const MAP_Province* place = nullptr;
	uint32_t owner = WORLD_NONE, color = 0;
	char people[EDITOR_NAME_SIZE] = { 0 };
	char give[EDITOR_NAME_SIZE * 2u] = { 0 };
	
	if (e->province == EDITOR_NONE || MAP_ProvinceGet(e->scenario->map, e->province)->area == 0) {
		UI_TextFaint(e->ui, "Right-click a province to select it.");
		return;
	}
	
	place = MAP_ProvinceGet(e->scenario->map, e->province);
	owner = editor_owner(e, e->province);
	color = place->system_color;
	editor_format_people(people, sizeof(people), world->provinces.array[e->province].population);
	UI_Swatch(e->ui, ENGINE_COLOR_RGBA(color & 0xFFu, color >> 8 & 0xFFu, color >> 16 & 0xFFu, 255), "%02X%02X%02X", color & 0xFFu, color >> 8 & 0xFFu, color >> 16 & 0xFFu);
	
	if (owner != WORLD_NONE) {
		UI_Swatch(e->ui, world->countries.array[owner].color, "%s", world->countries.array[owner].name);
	}
	
	else {
		UI_Swatch(e->ui, ENGINE_COLOR_BLACK, "Nobody");
	}
	
	UI_Columns(e->ui, 2);
	UI_Text(e->ui, "%s people", people);
	UI_Text(e->ui, "%u pixels", place->area);
	UI_Columns(e->ui, 2);
	UI_TextFaint(e->ui, "%u neighbor%s", place->neighbours.count, (place->neighbours.count == 1u) ? "" : "s");
	UI_TextFaint(e->ui, "%s, %u piece%s", place->coastal ? "coastal" : "inland", place->piece_count, (place->piece_count == 1u) ? "" : "s");
	UI_Columns(e->ui, 2);
	
	if (UI_Button(e->ui, "Zoom to", true)) {
		editor_focus_province(e, e->province);
	}
	
	UI_Tooltip(e->ui, "Key F");
	
	if (UI_Button(e->ui, "Paint with this", true)) {
		e->tool = EDITOR_TOOL_BRUSH;
		e->uses_selected = true;
	}
	
	if (owner != e->country) {
		snprintf(give, sizeof(give), "Give to %s", (e->country == WORLD_NONE) ? "nobody" : world->countries.array[e->country].name);
		
		if (UI_Button(e->ui, give, true)) {
			editor_begin_step(e, "assign province");
			editor_set_owner(e, e->province, e->country);
			editor_end_step(e);
		}
	}
}

static void editor_show_country(EDITOR* const e)
{
	WORLD* const world = e->scenario->world;
	const bool has_country = e->country != WORLD_NONE;
	WORLD_Country before = { .name = "" };
	UI_Edit edit = UI_UNCHANGED;
	UI_Columns(e->ui, 3);
	
	if (UI_Button(e->ui, "New", !e->is_step_open)) {
		editor_choose_country(e, editor_create_country(e));
		e->search[0] = '\0';
		e->tool = EDITOR_TOOL_COUNTRY;
		e->view->mode = VIEW_COUNTRIES;
		editor_say(e, false, "Type a name for the new country, then paint provinces with it.");
		editor_count_countries(e);
		e->reveals_country = true;
		e->wants_name = true;
	}
	
	if (UI_Button(e->ui, "Zoom to", has_country)) {
		editor_focus_country(e, e->country);
	}
	
	if (UI_Button(e->ui, "Delete", has_country && !e->is_step_open)) {
		editor_delete_country(e, e->country);
		editor_count_countries(e);
	}
	
	UI_Tooltip(e->ui, "Its provinces stay on the map and belong to nobody.");
	
	if (e->country == WORLD_NONE) {
		UI_TextFaint(e->ui, "Choose a country to edit it.");
		return;
	}
	
	if (e->named_country != e->country) {
		snprintf(e->name, sizeof(e->name), "%s", world->countries.array[e->country].name);
		e->named_country = e->country;
	}
	
	if (e->wants_name) {
		UI_InputFocus(e->ui, "#name");
		e->wants_name = false;
	}
	
	before = world->countries.array[e->country];
	edit = UI_Input(e->ui, "#name", "Name", e->name, sizeof(e->name));
	
	if (edit != UI_UNCHANGED && e->name[strspn(e->name, " ")] != '\0' && strcmp(e->name, before.name) != 0) {
		editor_start_edit(e, before);
		snprintf(world->countries.array[e->country].name, sizeof(world->countries.array[e->country].name), "%s", e->name);
	}
	
	if (edit == UI_CHANGED) {
		editor_finish_edit(e);
		e->named_country = EDITOR_NONE;
	}
	
	if (UI_Section(e->ui, "Color", false)) {
		before = world->countries.array[e->country];
		edit = UI_ColorPicker(e->ui, "#color", &world->countries.array[e->country].color);
		
		if (edit != UI_UNCHANGED) {
			editor_start_edit(e, before);
		}
		
		if (edit == UI_CHANGED) {
			editor_finish_edit(e);
		}
	}
}

static void editor_show_countries(EDITOR* const e)
{
	const WORLD* const world = e->scenario->world;
	uint32_t i = 0, count = 0, first = 0, last = 0;
	(void)UI_Input(e->ui, "#search", "Search", e->search, sizeof(e->search));
	UI_Columns(e->ui, 3);
	
	if (UI_Choice(e->ui, "Name", "", e->sort == EDITOR_SORT_NAME)) {
		e->sort = EDITOR_SORT_NAME;
	}
	
	if (UI_Choice(e->ui, "Provinces", "", e->sort == EDITOR_SORT_PROVINCES)) {
		e->sort = EDITOR_SORT_PROVINCES;
	}
	
	if (UI_Choice(e->ui, "People", "", e->sort == EDITOR_SORT_PEOPLE)) {
		e->sort = EDITOR_SORT_PEOPLE;
	}
	
	for (i = 0; i < e->totals.count; i++) {
		const uint32_t country = e->totals.array[i].country;
		
		if (e->search[0] == '\0' || (country != WORLD_NONE && SDL_strcasestr(world->countries.array[country].name, e->search) != nullptr)) {
			e->totals.array[count] = e->totals.array[i];
			count++;
		}
	}
	
	if (e->sort == EDITOR_SORT_NAME) {
		const char** const names = (const char**)editor_allocated(malloc(((size_t)count + 1u) * sizeof(*names)));
		editor_total* const sorted = (editor_total*)editor_allocated(malloc(((size_t)count + 1u) * sizeof(*sorted)));
		
		for (i = 0; i < count; i++) {
			names[i] = (e->totals.array[i].country == WORLD_NONE) ? "" : world->countries.array[e->totals.array[i].country].name;
		}
		
		qsort((void*)names, count, sizeof(*names), editor_compare_names);
		
		for (i = 0; i < count; i++) {
			const uint32_t country = (names[i][0] == '\0') ? WORLD_NONE : (uint32_t)((const WORLD_Country*)(const void*)(names[i] - offsetof(WORLD_Country, name)) - world->countries.array);
			uint32_t k = 0;
			
			while (e->totals.array[k].country != country) {
				k++;
			}
			
			sorted[i] = e->totals.array[k];
		}
		
		memcpy(e->totals.array, sorted, count * sizeof(*sorted));
		free((void*)names);
		free(sorted);
	}
	
	else {
		qsort(e->totals.array, count, sizeof(*e->totals.array), (e->sort == EDITOR_SORT_PEOPLE) ? editor_compare_people : editor_compare_provinces);
	}
	
	for (i = 0; i < count && e->reveals_country; i++) {
		if (e->totals.array[i].country == e->country) {
			UI_ListReveal(e->ui, "#countries", i);
		}
	}
	
	e->reveals_country = false;
	UI_ListBegin(e->ui, "#countries", count, &first, &last);
	
	for (i = first; i < last; i++) {
		const editor_total total = e->totals.array[i];
		const bool is_nobody = total.country == WORLD_NONE;
		char detail[EDITOR_NAME_SIZE] = { 0 };
		UI_RowState row = { .is_hovered = false };
		
		if (e->sort == EDITOR_SORT_PEOPLE) {
			editor_format_people(detail, sizeof(detail), total.people);
		}
		
		else {
			snprintf(detail, sizeof(detail), "%u", total.provinces);
		}
		
		row = UI_ListRow(e->ui, i, (UI_RowOptions) {
			.swatch = is_nobody ? &ENGINE_COLOR_BLACK : &world->countries.array[total.country].color,
			.text = is_nobody ? "Nobody" : world->countries.array[total.country].name,
			.detail = detail,
			.is_chosen = e->country == total.country,
			.is_faint = is_nobody,
		});
		
		if (row.is_clicked) {
			editor_choose_country(e, total.country);
		}
		
		if (row.is_double_clicked) {
			editor_focus_country(e, total.country);
		}
		
		if (row.is_hovered && !is_nobody) {
			e->listed = total.country;
		}
	}
	
	UI_ListEnd(e->ui);
}

static void editor_show_status(EDITOR* const e, const ENGINE_Vec2 point)
{
	static constexpr char hints[EDITOR_TOOL_COUNT][256] = {
		"Click a province to select it.",
		"Drag from inside a province to push its border.",
		"Drag to paint a new province.",
		"Drag from one province over others to join them.",
		"Draw a line across a province to split it.",
		"Rub over borders to smooth them.",
		"Drag over provinces to give them to the chosen country.",
	};
	const bool has_message = e->message[0] != '\0' && ENGINE_Time() - e->message_at < EDITOR_MESSAGE_TIME;
	const editor_pixel pixel = editor_pixel_of(point);
	
	if (UI_WindowBegin(e->ui, "#status", (UI_WindowOptions) { .is_bar = true })) {
		UI_Columns(e->ui, 2);
		
		if (has_message) {
			UI_TextColored(e->ui, e->is_message_bad ? EDITOR_COLOR_WARNING : EDITOR_COLOR_GOOD, "%s", e->message);
		}
		
		else {
			UI_TextFaint(e->ui, "%s", hints[e->tool]);
		}
		
		UI_TextRight(e->ui, "%d, %d    zoom %.2f    %.0f fps    F1 hides the editor", pixel.x, pixel.y, (double)MAP_Zoom(e->scenario->map), (double)ENGINE_WindowFPS(e->engine));
	}
	
	UI_WindowEnd(e->ui);
}

static void editor_request_save(EDITOR* const e, const char* const name, const bool is_main, const bool is_quiet)
{
	editor_request request = { .is_main = is_main, .is_quiet = is_quiet };
	
	if (is_main && e->target_count == 0) {
		editor_say(e, true, "The game's map files weren't found, so there is nowhere to save. Save a copy instead.");
		return;
	}
	
	snprintf(request.name, sizeof(request.name), "%s", name);
	EDITOR_PUSH(&e->requests, request);
}

static void editor_run_saves(EDITOR* const e, const bool is_waiting)
{
	do {
		if (e->save != nullptr && (is_waiting || SCENARIO_SaveIsDone(e->save))) {
			editor_finish_save(e);
		}
		
		if (e->save == nullptr && e->requests.count > 0 && !e->stroke.is_active) {
			SCENARIO_Paths paths[EDITOR_TARGET_MAXIMUM] = { [0] = { .provinces = nullptr } };
			editor_files copy = { .provinces = "" };
			uint32_t count = 0;
			e->saving = e->requests.array[0];
			e->requests.count--;
			memmove(e->requests.array, &e->requests.array[1], e->requests.count * sizeof(*e->requests.array));
			
			if (e->saving.is_main) {
				editor_back_up(e);
				
				for (count = 0; count < e->target_count; count++) {
					paths[count] = (SCENARIO_Paths) { .provinces = e->targets[count].provinces, .countries = e->targets[count].countries };
				}
			}
			
			else {
				copy = editor_copy_files(e, e->saving.name);
				paths[0] = (SCENARIO_Paths) { .provinces = copy.provinces, .countries = copy.countries };
				count = 1;
			}
			
			if (e->saving.is_main || strcmp(e->saving.name, EDITOR_AUTOSAVE) == 0) {
				e->autosaved_revision = e->revision;
				e->autosaved_at = ENGINE_Time();
			}
			
			e->saving_position = e->position;
			e->save = SCENARIO_SaveStart(e->scenario, paths, count);
		}
	} while (is_waiting && (e->save != nullptr || e->requests.count > 0));
}

static void editor_finish_save(EDITOR* const e)
{
	char message[EDITOR_MESSAGE_SIZE] = { 0 };
	const bool is_saved = SCENARIO_SaveFinish(e->save, message, sizeof(message));
	e->save = nullptr;
	
	if (!is_saved) {
		editor_say(e, true, "Not saved. %s", message);
		fprintf(stderr, "%s\n", message);
		return;
	}
	
	if (e->saving.is_main) {
		e->saved_position = e->saving_position;
	}
	
	if (!e->saving.is_quiet) {
		editor_say(e, false, e->saving.is_main ? "Saved the game's map" : "Saved the copy \"%s\"", e->saving.name);
	}
	
	editor_find_copies(e);
}

static void editor_back_up(EDITOR* const e)
{
	char name[EDITOR_NAME_SIZE] = { 0 };
	char folder[EDITOR_PATH_SIZE] = { 0 };
	editor_files files = { .provinces = "" };
	SDL_Time now = 0;
	SDL_DateTime date = { .year = 0 };
	
	if (e->has_backup) {
		return;
	}
	
	SDL_GetCurrentTime(&now);
	SDL_TimeToDateTime(now, &date, true);
	snprintf(name, sizeof(name), "before %04d-%02d-%02d %02d-%02d-%02d", date.year, date.month, date.day, date.hour, date.minute, date.second);
	files = editor_copy_files(e, name);
	snprintf(folder, sizeof(folder), "%s/%s", e->copies, name);
	
	if (SDL_CreateDirectory(folder) && SDL_CopyFile(e->targets[0].provinces, files.provinces) && SDL_CopyFile(e->targets[0].countries, files.countries)) {
		e->has_backup = true;
	}
	
	else {
		editor_say(e, true, "Couldn't back up the previous map: %s", SDL_GetError());
	}
}

static editor_files editor_copy_files(const EDITOR* const e, const char* const name)
{
	editor_files files = { .provinces = "" };
	snprintf(files.provinces, sizeof(files.provinces), "%s/%s/world.png", e->copies, name);
	snprintf(files.countries, sizeof(files.countries), "%s/%s/countries.txt", e->copies, name);
	return files;
}

static void editor_load(EDITOR* const e, const editor_files files, const char* const name, const bool is_main)
{
	char message[EDITOR_MESSAGE_SIZE] = { 0 };
	const SCENARIO_Paths paths = { .provinces = files.provinces, .countries = files.countries };
	editor_finish_stroke(e);
	editor_finish_edit(e);
	
	if (editor_has_unsaved(e)) {
		editor_request_save(e, "before loading", false, true);
	}
	
	editor_run_saves(e, true);
	
	if (!SCENARIO_Load(e->scenario, paths, message, sizeof(message))) {
		editor_say(e, true, "Couldn't load %s. %s", name, message);
		return;
	}
	
	MAP_Update(e->scenario->map, false);
	e->changes.count = 0;
	e->values.count = 0;
	e->steps.count = 0;
	e->position = 0;
	e->saved_position = is_main ? 0u : EDITOR_NONE;
	e->revision++;
	e->province = EDITOR_NONE;
	memset(e->problems.last, 0, sizeof(e->problems.last));
	editor_choose_country(e, WORLD_NONE);
	editor_count_countries(e);
	editor_say(e, message[0] != '\0', "Loaded %s%s%s", name, (message[0] != '\0') ? ". " : "", message);
}

static void editor_find_copies(EDITOR* const e)
{
	int count = 0, i = 0;
	char** const entries = SDL_GlobDirectory(e->copies, "*", 0, &count);
	e->saved_copies.count = 0;
	e->chosen_copy = EDITOR_NONE;
	
	for (i = 0; entries != nullptr && i < count; i++) {
		const editor_files files = editor_copy_files(e, entries[i]);
		
		if (strlen(entries[i]) < EDITOR_NAME_SIZE && SDL_GetPathInfo(files.provinces, nullptr) && SDL_GetPathInfo(files.countries, nullptr)) {
			e->saved_copies.array = (char(*)[EDITOR_NAME_SIZE])editor_reserved(e->saved_copies.array, e->saved_copies.count, &e->saved_copies.capacity, EDITOR_NAME_SIZE);
			snprintf(e->saved_copies.array[e->saved_copies.count], EDITOR_NAME_SIZE, "%s", entries[i]);
			e->saved_copies.count++;
		}
	}
	
	SDL_free((void*)entries);
}

static void editor_clean_name(char* const name, const bool is_file)
{
	size_t size = strlen(name), i = 0;
	
	for (i = 0; i < size; i++) {
		const bool is_unsafe = (uint8_t)name[i] < 32u || (is_file && strchr("\\/:*?\"<>|", name[i]) != nullptr);
		name[i] = is_unsafe ? '-' : name[i];
	}
	
	while (size > 0 && (name[size - 1u] == ' ' || (is_file && name[size - 1u] == '.'))) {
		size--;
		name[size] = '\0';
	}
	
	while (name[0] == ' ') {
		memmove(name, &name[1], strlen(name));
	}
}

