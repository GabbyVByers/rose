
/*
 *   Source [editor.c]
 */

#include "editor.h"
#include "input.h"
#include "memory.h"
#include "view.h"
#include <SDL3/SDL.h>
#include <assert.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

constexpr static uint32_t EDITOR_NONE = UINT32_MAX;
constexpr static uint32_t EDITOR_CRUMB_SIZE = 40u;
constexpr static uint32_t EDITOR_CUT_SIZE = 6u;
constexpr static uint32_t EDITOR_TINY_AREA = 14u;
constexpr static uint32_t EDITOR_SMOOTH_WINDOW = 25u;
constexpr static uint32_t EDITOR_CIRCLE_SIDES = 96u;
constexpr static uint32_t EDITOR_COPY_ROWS = 4u;
constexpr static float EDITOR_BRUSH_MAXIMUM = 150.0f;
constexpr static float EDITOR_FOCUS_ZOOM = 12.0f;
constexpr static size_t EDITOR_PATH_SIZE = 1024u;
constexpr static size_t EDITOR_FOLDER_SIZE = 960u;
constexpr static size_t EDITOR_NAME_SIZE = 64u;
constexpr static size_t EDITOR_MESSAGE_SIZE = 512u;

constexpr static char EDITOR_AUTOSAVE[] = "autosave";
constexpr static char EDITOR_BEFORE_LOADING[] = "before loading";
constexpr static uint64_t EDITOR_MESSAGE_TIME = 7000u;
constexpr static uint64_t EDITOR_AUTOSAVE_TIME = 120000u;
constexpr static uint64_t EDITOR_SMOOTH_TIME = 30u;

constexpr static MATHS_Color EDITOR_COLOR_LISTED = { .r = 1.0f, .g = 1.0f, .b = 1.0f, .a = 0.4f };

constexpr static int editor_side_x[4] = { 1, 0, -1, 0 };
constexpr static int editor_side_y[4] = { 0, 1, 0, -1 };

typedef enum : uint32_t {
	EDITOR_TOOL_SELECT,
	EDITOR_TOOL_BRUSH,
	EDITOR_TOOL_NEW,
	EDITOR_TOOL_MERGE,
	EDITOR_TOOL_CUT,
	EDITOR_TOOL_SMOOTH,
	EDITOR_TOOL_ASSIGN,
	EDITOR_TOOL_COUNT,
} editor_tool;

typedef enum : uint32_t {
	EDITOR_SORT_NAME,
	EDITOR_SORT_PROVINCES,
	EDITOR_SORT_PEOPLE,
} editor_sort;

typedef enum {
	EDITOR_PROBLEM_TINY,
	EDITOR_PROBLEM_SCATTERED,
	EDITOR_PROBLEM_UNOWNED,
} editor_problem;

typedef enum {
	EDITOR_LINE_SHADE,
	EDITOR_LINE_LIGHT,
	EDITOR_LINE_COUNT,
} editor_line;

typedef enum {
	EDITOR_CHANGE_PIXEL,
	EDITOR_CHANGE_OWNER,
	EDITOR_CHANGE_COUNTRY,
} editor_change_kind;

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
	const char* name;
	MATHS_Color color;
	uint32_t provinces;
	uint64_t people;
	uint64_t order;
} editor_total;

typedef struct {
	editor_pixel* array;
	uint32_t count;
	uint32_t capacity;
} editor_pixels;

struct EDITOR {
	GPU* gpu;
	GUI* gui;
	SCENARIO* scenario;
	const char* folder;
	const char* copies;
	bool is_open;
	editor_tool tool;
	float brush_size;
	bool uses_selected;
	bool is_coast_locked;
	bool is_country_locked;
	bool absorbs_crumbs;
	bool merges_pieces;
	uint32_t country;
	uint32_t drafted;
	WORLD_Country draft;
	WORLD_Country recorded;
	struct { bool is_active; editor_tool tool; uint32_t province; uint32_t country; MATHS_Vec2 last; uint64_t smoothed; } stroke;
	editor_pixels path;
	editor_pixels pixels;
	uint32_t large_piece;
	struct { MATHS_Vec2* array; uint32_t count; uint32_t capacity; } trail;
	struct { uint32_t* array; uint32_t count; uint32_t capacity; } labels;
	struct { GPU_Line* array; uint32_t count; uint32_t capacity; } lines;
	GPU_Buffer* line_buffer;
	GPU_Buffer* line_styles;
	struct { editor_change* array; uint32_t count; uint32_t capacity; } changes;
	struct { WORLD_Country* array; uint32_t count; uint32_t capacity; } values;
	struct { editor_step* array; uint32_t count; uint32_t capacity; } steps;
	bool is_step_open;
	uint32_t position;
	uint32_t saved_position;
	uint32_t revision;
	struct { editor_total* array; uint32_t count; uint32_t capacity; } totals;
	editor_sort sort;
	char search[EDITOR_NAME_SIZE];
	GUI_Rows country_rows;
	bool reveals_country;
	uint32_t listed;
	bool shows_problems;
	bool shows_copies;
	struct { char (*array)[EDITOR_NAME_SIZE]; uint32_t count; uint32_t capacity; } saved_copies;
	GUI_Rows copy_rows;
	uint32_t chosen_copy;
	char copy_name[EDITOR_NAME_SIZE];
	SCENARIO_Save* save;
	char saving[EDITOR_NAME_SIZE];
	uint32_t saving_position;
	uint32_t autosaved_revision;
	uint64_t autosaved_at;
	bool has_backup;
	char message[EDITOR_MESSAGE_SIZE];
	uint64_t message_until;
};

static void editor_show_window(EDITOR*);
static void editor_show_button(EDITOR*, const char*, void (*)(EDITOR*));
static void editor_show_province(EDITOR*);
static void editor_show_problem(EDITOR*, const char*, editor_problem);
static void editor_show_copies(EDITOR*);
static void editor_show_countries(EDITOR*);
static const char* editor_message(const EDITOR*);
static void editor_say(EDITOR*, const char*, ...) __attribute__((format(gnu_printf, 2, 3)));
static void editor_undo(EDITOR*);
static void editor_redo(EDITOR*);
static void editor_save(EDITOR*);
static void editor_reload(EDITOR*);
static void editor_save_copy(EDITOR*);
static void editor_load_copy(EDITOR*);
static void editor_focus_province(EDITOR*);
static void editor_move_capital(EDITOR*);
static void editor_give_province(EDITOR*);
static void editor_create_country(EDITOR*);
static void editor_focus_country(EDITOR*);
static void editor_focus_box(EDITOR*, MAP_Box);
static void editor_delete_country(EDITOR*);
static bool editor_has_province(const EDITOR*);
static bool editor_is_capital(const EDITOR*);
static bool editor_is_problem(const EDITOR*, editor_problem, uint32_t);
static void editor_count_countries(EDITOR*);
static int editor_compare_totals(const void*, const void*);
static void editor_format_people(char*, size_t, uint64_t);
static void editor_follow_country(EDITOR*);
static void editor_apply_draft(const EDITOR*);
static void editor_finish_edit(EDITOR*);
static bool editor_is_edited(const EDITOR*);
static bool editor_has_unsaved(const EDITOR*);
static void editor_begin_step(EDITOR*, const char*);
static void editor_end_step(EDITOR*);
static void editor_apply(EDITOR*, const editor_change*, uint32_t);
static void editor_set_pixel(EDITOR*, int, int, uint32_t);
static void editor_set_owner(EDITOR*, uint32_t, uint32_t);
static void editor_set_country(EDITOR*, uint32_t, WORLD_Country, WORLD_Country);
static void editor_set_capital(EDITOR*, uint32_t, uint32_t);
static bool editor_may_paint(const EDITOR*, uint32_t, uint32_t);
static uint32_t editor_owner(const EDITOR*, uint32_t);
static uint32_t editor_province_at(const EDITOR*, int, int);
static bool editor_resize_brush(EDITOR*, bool);
static void editor_use_tool(EDITOR*, MATHS_Vec2, bool);
static void editor_start_stroke(EDITOR*, MATHS_Vec2);
static void editor_continue_stroke(EDITOR*, MATHS_Vec2);
static void editor_finish_stroke(EDITOR*);
static void editor_cancel_stroke(EDITOR*);
static void editor_pick(EDITOR*, MATHS_Vec2);
static editor_pixel editor_pixel_of(MATHS_Vec2);
static void editor_collect_line(EDITOR*, editor_pixel, editor_pixel);
static void editor_collect_brush(EDITOR*, MATHS_Vec2, MATHS_Vec2);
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
static void editor_highlight(EDITOR*, MATHS_Vec2, bool);
static void editor_outline_tool(EDITOR*, MATHS_Vec2);
static void editor_push_line(EDITOR*, MATHS_Vec2, MATHS_Vec2);
static void editor_start_save(EDITOR*, const char*);
static bool editor_finish_save(EDITOR*);
static void editor_back_up(EDITOR*);
static void editor_load(EDITOR*, const char*);
static void editor_find_copies(EDITOR*);
static void editor_clean_name(char*, bool);

/*
 *   API
 */

EDITOR* EDITOR_Create(GPU* const gpu, GUI* const gui, SCENARIO* const scenario, const EDITOR_Options options)
{
	constexpr static GPU_LineStyle styles[EDITOR_LINE_COUNT] = {
		[EDITOR_LINE_SHADE] = { .color = { .r = 0.0f, .g = 0.0f, .b = 0.0f, .a = 0.6f }, .width = 3.5f },
		[EDITOR_LINE_LIGHT] = { .color = { .r = 1.0f, .g = 1.0f, .b = 1.0f, .a = 1.0f }, .width = 1.5f },
	};
	EDITOR* const e = MEMORY_CREATE(EDITOR, 1);
	SDL_PathInfo autosave = { .size = 0 }, current = { .size = 0 };
	char path[EDITOR_PATH_SIZE] = { 0 };
	e->gpu = gpu;
	e->gui = gui;
	e->scenario = scenario;
	e->folder = options.folder;
	e->copies = options.copies;
	e->is_open = true;
	e->tool = EDITOR_TOOL_SELECT;
	e->brush_size = 9.0f;
	e->is_coast_locked = true;
	e->absorbs_crumbs = true;
	e->country = WORLD_NONE;
	e->drafted = WORLD_NONE;
	e->sort = EDITOR_SORT_PROVINCES;
	e->line_buffer = GPU_BufferCreate(gpu, sizeof(GPU_Line));
	e->line_styles = GPU_BufferCreate(gpu, sizeof(GPU_LineStyle));
	GPU_BufferUpdate(e->line_styles, styles, EDITOR_LINE_COUNT);
	editor_find_copies(e);
	snprintf(path, sizeof(path), "%s/%s", e->folder, SCENARIO_FILES[0]);
	SDL_GetPathInfo(path, &current);
	snprintf(path, sizeof(path), "%s/%s/%s", e->copies, EDITOR_AUTOSAVE, SCENARIO_FILES[0]);
	
	if (SDL_GetPathInfo(path, &autosave) && autosave.modify_time > current.modify_time) {
		editor_say(e, "Unsaved work from last time is in the copy \"%s\".", EDITOR_AUTOSAVE);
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
		editor_start_save(e, EDITOR_AUTOSAVE);
	}
	
	(void)editor_finish_save(e);
	GPU_BufferDestroy(e->line_buffer);
	GPU_BufferDestroy(e->line_styles);
	free(e->path.array);
	free(e->pixels.array);
	free(e->trail.array);
	free(e->labels.array);
	free(e->lines.array);
	free(e->changes.array);
	free(e->values.array);
	free(e->steps.array);
	free(e->totals.array);
	free(e->saved_copies.array);
	free(e);
}

void EDITOR_Update(EDITOR* const e)
{
	const bool is_autosave_due = SDL_GetTicks() - e->autosaved_at > EDITOR_AUTOSAVE_TIME;
	MATHS_Vec2 point = { .x = 0.0f };
	bool has_mouse = false;
	e->country = WORLD_CountryExists(e->scenario->world, e->country) ? e->country : WORLD_NONE;
	e->listed = WORLD_NONE;
	e->lines.count = 0;
	editor_show_window(e);
	editor_follow_country(e);
	has_mouse = !GUI_HasMouse(e->gui);
	MAP_Update(e->scenario->map, has_mouse && !editor_resize_brush(e, has_mouse));
	point = MAP_FromScreen(e->scenario->map, input.mouse);
	
	if (e->is_open) {
		editor_use_tool(e, point, has_mouse);
		editor_highlight(e, point, has_mouse);
	}
	
	else {
		editor_finish_stroke(e);
	}
	
	if (editor_has_unsaved(e) && e->autosaved_revision != e->revision && is_autosave_due && !e->stroke.is_active) {
		editor_start_save(e, EDITOR_AUTOSAVE);
	}
	
	if (e->save != nullptr && SCENARIO_SaveIsDone(e->save)) {
		(void)editor_finish_save(e);
	}
}

void EDITOR_Draw(const EDITOR* const e)
{
	if (e->lines.count == 0) {
		return;
	}
	
	GPU_BufferUpdate(e->line_buffer, e->lines.array, e->lines.count);
	GPU_LinesBegin(e->gpu, e->line_styles, MAP_Camera(e->scenario->map));
	GPU_LinesDraw(e->line_buffer);
	GPU_LinesEnd(e->gpu);
}

/*
 *   Internal
 */

static void editor_show_window(EDITOR* const e)
{
	GUI* const gui = e->gui;
	GUI_WindowBegin(gui, "Map editor [F1]", &e->is_open, 0.0f);
	GUI_Columns(gui, 2);
	editor_show_button(e, "Undo [Ctrl+Z]", editor_undo);
	editor_show_button(e, "Redo [Ctrl+Y]", editor_redo);
	editor_show_button(e, editor_has_unsaved(e) ? "Save* [Ctrl+S]" : "Save [Ctrl+S]", editor_save);
	editor_show_button(e, "Back to last save", editor_reload);
	
	if (GUI_Fold(gui, "Check the map", &e->shows_problems)) {
		editor_show_problem(e, "Tiny provinces", EDITOR_PROBLEM_TINY);
		editor_show_problem(e, "Scattered inland provinces", EDITOR_PROBLEM_SCATTERED);
		editor_show_problem(e, "Provinces without a country", EDITOR_PROBLEM_UNOWNED);
	}
	
	if (GUI_Fold(gui, "Copies of the map", &e->shows_copies)) {
		GUI_Input(gui, "Name", e->copy_name, sizeof(e->copy_name));
		editor_show_button(e, "Save a copy under this name", editor_save_copy);
		editor_show_copies(e);
		editor_show_button(e, "Load the chosen copy", editor_load_copy);
	}
	
	GUI_Title(gui, "Tools");
	GUI_Columns(gui, 2);
	GUI_Choice(gui, "Select [V]", &e->tool, EDITOR_TOOL_SELECT);
	GUI_Choice(gui, "Brush [B]", &e->tool, EDITOR_TOOL_BRUSH);
	GUI_Choice(gui, "New province [N]", &e->tool, EDITOR_TOOL_NEW);
	GUI_Choice(gui, "Merge [M]", &e->tool, EDITOR_TOOL_MERGE);
	GUI_Choice(gui, "Cut [X]", &e->tool, EDITOR_TOOL_CUT);
	GUI_Choice(gui, "Smooth [S]", &e->tool, EDITOR_TOOL_SMOOTH);
	GUI_Choice(gui, "Assign [C]", &e->tool, EDITOR_TOOL_ASSIGN);
	GUI_Columns(gui, 1);
	GUI_Paragraph(gui, 3, editor_message(e));
	GUI_Slider(gui, "Brush size", &e->brush_size, 1.0f, EDITOR_BRUSH_MAXIMUM, 1.0f);
	GUI_Checkbox(gui, "Brush paints the selected province", &e->uses_selected);
	GUI_Checkbox(gui, "Merge takes only the piece you touch", &e->merges_pieces);
	GUI_Checkbox(gui, "Keep country borders", &e->is_country_locked);
	GUI_Checkbox(gui, "Keep the coastline", &e->is_coast_locked);
	GUI_Checkbox(gui, "Clean up cut-off crumbs", &e->absorbs_crumbs);
	GUI_Title(gui, "Province");
	editor_show_province(e);
	GUI_Columns(gui, 2);
	editor_show_button(e, "Zoom to it [F]", editor_focus_province);
	editor_show_button(e, "Make it the capital", editor_move_capital);
	GUI_Columns(gui, 1);
	editor_show_button(e, "Give it to the country below", editor_give_province);
	GUI_Title(gui, "Country");
	GUI_Input(gui, "Name", e->draft.name, sizeof(e->draft.name));
	GUI_Color(gui, "Color", &e->draft.color);
	GUI_Columns(gui, 3);
	editor_show_button(e, "New", editor_create_country);
	editor_show_button(e, "Zoom to it", editor_focus_country);
	editor_show_button(e, "Delete", editor_delete_country);
	GUI_Title(gui, "All countries");
	GUI_Input(gui, "Search", e->search, sizeof(e->search));
	GUI_Columns(gui, 3);
	GUI_Choice(gui, "By name", &e->sort, EDITOR_SORT_NAME);
	GUI_Choice(gui, "By provinces", &e->sort, EDITOR_SORT_PROVINCES);
	GUI_Choice(gui, "By people", &e->sort, EDITOR_SORT_PEOPLE);
	GUI_Columns(gui, 1);
	editor_show_countries(e);
	GUI_WindowEnd(gui);
}

static void editor_show_button(EDITOR* const e, const char* const label, void (* const action)(EDITOR*))
{
	if (GUI_Button(e->gui, label)) {
		editor_finish_stroke(e);
		editor_finish_edit(e);
		action(e);
	}
}

static void editor_show_province(EDITOR* const e)
{
	const WORLD* const world = e->scenario->world;
	const uint32_t owner = editor_owner(e, e->scenario->selected);
	const MAP_Province* place = nullptr;
	char people[EDITOR_NAME_SIZE] = { 0 };
	
	if (!editor_has_province(e)) {
		GUI_Paragraph(e->gui, 3, "Right-click a province to select it.");
		return;
	}
	
	place = MAP_ProvinceGet(e->scenario->map, e->scenario->selected);
	editor_format_people(people, sizeof(people), world->provinces.array[e->scenario->selected].population);
	GUI_Swatch(e->gui, (owner == WORLD_NONE) ? MATHS_COLOR_BLACK : world->countries.array[owner].color);
	GUI_Text(e->gui, "%s\t%s", (owner == WORLD_NONE) ? "Nobody" : world->countries.array[owner].name, editor_is_capital(e) ? "capital" : "");
	GUI_Text(e->gui, "People: %s\tpixels: %u", people, place->area);
	GUI_Text(e->gui, "Neighbors: %u\tpieces: %u%s", place->neighbours.count, place->piece_count, place->coastal ? ", coastal" : "");
}

static void editor_show_problem(EDITOR* const e, const char* const label, const editor_problem problem)
{
	const uint32_t count = MAP_ProvinceCount(e->scenario->map);
	const uint32_t start = (e->scenario->selected == MAP_NONE) ? 0u : (e->scenario->selected + 1u);
	uint32_t found = 0, next = EDITOR_NONE, i = 0;
	char text[EDITOR_NAME_SIZE] = { 0 };
	
	for (i = 0; i < count; i++) {
		const uint32_t province = (start + i) % count;
		
		if (editor_is_problem(e, problem, province)) {
			next = (next == EDITOR_NONE) ? province : next;
			found++;
		}
	}
	
	snprintf(text, sizeof(text), "%s\t%u", label, found);
	
	if (GUI_Button(e->gui, text) && next != EDITOR_NONE) {
		e->scenario->selected = next;
		editor_focus_province(e);
	}
}

static void editor_show_copies(EDITOR* const e)
{
	uint32_t i = 0;
	GUI_List(e->gui, &e->copy_rows, e->saved_copies.count, EDITOR_COPY_ROWS);
	
	for (i = e->copy_rows.first; i < e->copy_rows.last; i++) {
		GUI_Choice(e->gui, e->saved_copies.array[i], &e->chosen_copy, i);
	}
}

static void editor_show_countries(EDITOR* const e)
{
	const uint32_t half = (e->country_rows.last - e->country_rows.first) / 2u;
	uint32_t i = 0;
	editor_count_countries(e);
	
	for (i = 0; i < e->totals.count && e->reveals_country; i++) {
		if (e->totals.array[i].country == e->country && (i < e->country_rows.first || i >= e->country_rows.last)) {
			e->country_rows.first = (i > half) ? (i - half) : 0u;
		}
	}
	
	e->reveals_country = false;
	GUI_List(e->gui, &e->country_rows, e->totals.count, 0);
	
	for (i = e->country_rows.first; i < e->country_rows.last; i++) {
		const editor_total* const total = &e->totals.array[i];
		char number[EDITOR_NAME_SIZE] = { 0 }, text[EDITOR_NAME_SIZE * 2u] = { 0 };
		editor_format_people(number, sizeof(number), (e->sort == EDITOR_SORT_PEOPLE) ? total->people : total->provinces);
		snprintf(text, sizeof(text), "%s\t%s", total->name, number);
		GUI_Swatch(e->gui, total->color);
		GUI_Choice(e->gui, text, &e->country, total->country);
		e->listed = GUI_IsHovered(e->gui) ? total->country : e->listed;
	}
}

static const char* editor_message(const EDITOR* const e)
{
	constexpr static char hints[EDITOR_TOOL_COUNT][EDITOR_NAME_SIZE * 2u] = {
		[EDITOR_TOOL_SELECT] = "Click a province to select it. Right-click does this with every tool.",
		[EDITOR_TOOL_BRUSH] = "Drag from inside a province to push its border. Hold Shift to paint with the selected one.",
		[EDITOR_TOOL_NEW] = "Drag to paint a new province for the country you start in.",
		[EDITOR_TOOL_MERGE] = "Drag from one province over others to join them to it.",
		[EDITOR_TOOL_CUT] = "Draw a line across a province to split it.",
		[EDITOR_TOOL_SMOOTH] = "Rub over borders to smooth them.",
		[EDITOR_TOOL_ASSIGN] = "Drag over provinces to give them to the country chosen below.",
	};
	return (SDL_GetTicks() < e->message_until) ? e->message : hints[e->tool];
}

static void editor_say(EDITOR* const e, const char* const format, ...)
{
	va_list arguments = { 0 };
	va_start(arguments, format);
	vsnprintf(e->message, sizeof(e->message), format, arguments);
	va_end(arguments);
	e->message_until = SDL_GetTicks() + EDITOR_MESSAGE_TIME;
}

static void editor_undo(EDITOR* const e)
{
	uint32_t i = 0, first = 0;
	
	if (e->position == 0) {
		return;
	}
	
	first = e->steps.array[e->position - 1u].first;
	i = (e->position < e->steps.count) ? e->steps.array[e->position].first : e->changes.count;
	
	while (i > first) {
		i--;
		editor_apply(e, &e->changes.array[i], e->changes.array[i].before);
	}
	
	e->position--;
	e->revision++;
	editor_say(e, "Undid: %s", e->steps.array[e->position].name);
}

static void editor_redo(EDITOR* const e)
{
	uint32_t i = 0, last = 0;
	
	if (e->position == e->steps.count) {
		return;
	}
	
	last = (e->position + 1u < e->steps.count) ? e->steps.array[e->position + 1u].first : e->changes.count;
	
	for (i = e->steps.array[e->position].first; i < last; i++) {
		editor_apply(e, &e->changes.array[i], e->changes.array[i].after);
	}
	
	editor_say(e, "Redid: %s", e->steps.array[e->position].name);
	e->position++;
	e->revision++;
}

static void editor_save(EDITOR* const e)
{
	editor_start_save(e, "");
}

static void editor_reload(EDITOR* const e)
{
	editor_load(e, "");
}

static void editor_save_copy(EDITOR* const e)
{
	editor_clean_name(e->copy_name, true);
	
	if (e->copy_name[0] == '\0') {
		editor_say(e, "Type a name for the copy first.");
		return;
	}
	
	editor_start_save(e, e->copy_name);
}

static void editor_load_copy(EDITOR* const e)
{
	char name[EDITOR_NAME_SIZE] = { 0 };
	
	if (e->chosen_copy >= e->saved_copies.count) {
		editor_say(e, "Choose a copy from the list first.");
		return;
	}
	
	snprintf(name, sizeof(name), "%s", e->saved_copies.array[e->chosen_copy]);
	editor_load(e, name);
}

static void editor_focus_province(EDITOR* const e)
{
	if (editor_has_province(e)) {
		editor_focus_box(e, MAP_ProvinceGet(e->scenario->map, e->scenario->selected)->box);
	}
}

static void editor_move_capital(EDITOR* const e)
{
	const uint32_t owner = editor_owner(e, e->scenario->selected);
	
	if (editor_has_province(e) && owner != WORLD_NONE && !editor_is_capital(e)) {
		editor_begin_step(e, "move capital");
		editor_set_capital(e, owner, e->scenario->selected);
		editor_end_step(e);
	}
}

static void editor_give_province(EDITOR* const e)
{
	if (editor_has_province(e)) {
		editor_begin_step(e, "assign province");
		editor_set_owner(e, e->scenario->selected, e->country);
		editor_end_step(e);
	}
}

static void editor_create_country(EDITOR* const e)
{
	const float hue = (float)e->scenario->world->countries.count * 0.61803399f;
	const float turn = (hue - floorf(hue)) * 6.0f;
	const WORLD_Country country = {
		.name = "New country",
		.color = MATHS_COLOR_RGBA(
			roundf(90.0f + 120.0f * MATHS_Clamp(fabsf(turn - 3.0f) - 1.0f, 0.0f, 1.0f)),
			roundf(90.0f + 120.0f * MATHS_Clamp(2.0f - fabsf(turn - 2.0f), 0.0f, 1.0f)),
			roundf(90.0f + 120.0f * MATHS_Clamp(2.0f - fabsf(turn - 4.0f), 0.0f, 1.0f)),
			255
		),
		.capital = WORLD_NONE,
	};
	e->country = WORLD_CountryCreate(e->scenario->world, (WORLD_Country) { .color = country.color, .capital = WORLD_NONE });
	editor_begin_step(e, "new country");
	editor_set_country(e, e->country, e->scenario->world->countries.array[e->country], country);
	editor_end_step(e);
	editor_follow_country(e);
	e->draft.name[0] = '\0';
	e->search[0] = '\0';
	e->reveals_country = true;
	e->tool = EDITOR_TOOL_ASSIGN;
	settings.mode = SETTINGS_COUNTRIES;
	GUI_Focus(e->gui, e->draft.name);
	editor_say(e, "Type a name for the new country, then drag over provinces to give them to it.");
}

static void editor_focus_country(EDITOR* const e)
{
	MAP_Box box = { .left = UINT32_MAX, .top = UINT32_MAX };
	uint32_t i = 0;
	
	for (i = 0; i < MAP_ProvinceCount(e->scenario->map) && e->country != WORLD_NONE; i++) {
		const MAP_Province* const place = MAP_ProvinceGet(e->scenario->map, i);
		
		if (editor_owner(e, i) == e->country && place->area > 0) {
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
	const MATHS_Vec2 window = GPU_FrameSize(e->gpu);
	const float across = window.x * 0.5f / (float)(box.right - box.left), down = window.y * 0.5f / (float)(box.bottom - box.top);
	const MATHS_Vec2 middle = { .x = (float)(box.left + box.right) * 0.5f, .y = (float)(box.top + box.bottom) * 0.5f };
	MAP_Focus(e->scenario->map, middle, fminf(fminf(across, down), EDITOR_FOCUS_ZOOM));
}

static void editor_delete_country(EDITOR* const e)
{
	const uint32_t country = e->country;
	WORLD_Country before = { .name = "" };
	uint32_t i = 0;
	
	if (country == WORLD_NONE) {
		return;
	}
	
	before = e->scenario->world->countries.array[country];
	editor_begin_step(e, "delete country");
	
	for (i = 0; i < MAP_ProvinceCount(e->scenario->map); i++) {
		if (editor_owner(e, i) == country) {
			editor_set_owner(e, i, WORLD_NONE);
		}
	}
	
	editor_set_country(e, country, before, (WORLD_Country) { .color = before.color, .capital = WORLD_NONE });
	editor_end_step(e);
	e->country = WORLD_NONE;
	editor_say(e, "Deleted %s. Ctrl+Z brings it back.", before.name);
}

static bool editor_has_province(const EDITOR* const e)
{
	return e->scenario->selected != MAP_NONE && MAP_ProvinceGet(e->scenario->map, e->scenario->selected)->area > 0;
}

static bool editor_is_capital(const EDITOR* const e)
{
	const uint32_t owner = editor_owner(e, e->scenario->selected);
	return owner != WORLD_NONE && SCENARIO_CountryCapital(e->scenario, owner) == e->scenario->selected;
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

static void editor_count_countries(EDITOR* const e)
{
	const WORLD* const world = e->scenario->world;
	const uint32_t count = world->countries.count;
	uint32_t i = 0, kept = 0;
	e->totals.count = count + 1u;
	MEMORY_RESERVE(&e->totals);
	e->totals.array[count] = (editor_total) { .country = WORLD_NONE, .name = "Nobody", .color = MATHS_COLOR_BLACK };
	
	for (i = 0; i < count; i++) {
		const WORLD_Country* const country = &world->countries.array[i];
		e->totals.array[i] = (editor_total) { .country = i, .name = country->name, .color = country->color };
	}
	
	for (i = 0; i < world->provinces.count; i++) {
		const uint32_t owner = world->provinces.array[i].owner;
		
		if (MAP_ProvinceGet(e->scenario->map, i)->area > 0) {
			editor_total* const total = &e->totals.array[(owner == WORLD_NONE) ? count : owner];
			total->provinces++;
			total->people += world->provinces.array[i].population;
		}
	}
	
	for (i = 0; i <= count; i++) {
		editor_total total = e->totals.array[i];
		total.order = (e->sort == EDITOR_SORT_PEOPLE) ? total.people : (e->sort == EDITOR_SORT_PROVINCES) ? total.provinces : 0u;
		
		if (total.name[0] != '\0' && SDL_strcasestr(total.name, e->search) != nullptr) {
			e->totals.array[kept] = total;
			kept++;
		}
	}
	
	e->totals.count = kept;
	qsort(e->totals.array, kept, sizeof(*e->totals.array), editor_compare_totals);
}

static int editor_compare_totals(const void* const a, const void* const b)
{
	const editor_total* const x = (const editor_total*)a;
	const editor_total* const y = (const editor_total*)b;
	const int order = (x->order < y->order) - (x->order > y->order), name = SDL_strcasecmp(x->name, y->name);
	return (order != 0) ? order : (name != 0) ? name : (x->country > y->country) - (x->country < y->country);
}

static void editor_format_people(char* const out_text, const size_t size, const uint64_t people)
{
	if (people >= 1'000'000u) {
		snprintf(out_text, size, "%.1f million", (double)people / 1e6);
	}
	
	else if (people >= 1000u) {
		snprintf(out_text, size, "%u,%03u", (uint32_t)(people / 1000u), (uint32_t)(people % 1000u));
	}
	
	else {
		snprintf(out_text, size, "%u", (uint32_t)people);
	}
}

static void editor_follow_country(EDITOR* const e)
{
	const bool is_busy = GUI_HasKeyboard(e->gui) || (input.buttons_held & SDL_BUTTON_LMASK) != 0;
	
	if (e->stroke.is_active) {
		return;
	}
	
	if (e->drafted != WORLD_NONE && e->drafted == e->country && is_busy) {
		editor_apply_draft(e);
		return;
	}
	
	editor_finish_edit(e);
	e->drafted = e->country;
	e->draft = (e->country == WORLD_NONE) ? (WORLD_Country) { .color = MATHS_COLOR_BLACK } : e->scenario->world->countries.array[e->country];
	e->recorded = e->draft;
}

static void editor_apply_draft(const EDITOR* const e)
{
	WORLD_Country country = e->scenario->world->countries.array[e->drafted];
	char name[sizeof(country.name)] = { 0 };
	snprintf(name, sizeof(name), "%s", e->draft.name);
	editor_clean_name(name, false);
	snprintf(country.name, sizeof(country.name), "%s", (name[0] != '\0') ? name : e->recorded.name);
	country.color = e->draft.color;
	SCENARIO_CountrySet(e->scenario, e->drafted, country);
}

static void editor_finish_edit(EDITOR* const e)
{
	const uint32_t country = e->drafted;
	WORLD_Country after = { .name = "" }, before = { .name = "" };
	
	if (country == WORLD_NONE) {
		return;
	}
	
	editor_apply_draft(e);
	
	if (editor_is_edited(e)) {
		after = e->scenario->world->countries.array[country];
		before = e->recorded;
		before.capital = after.capital;
		editor_begin_step(e, "edit country");
		editor_set_country(e, country, before, after);
		editor_end_step(e);
	}
	
	e->drafted = WORLD_NONE;
}

static bool editor_is_edited(const EDITOR* const e)
{
	const WORLD_Country* const country = (e->drafted == WORLD_NONE) ? nullptr : &e->scenario->world->countries.array[e->drafted];
	return country != nullptr && (strcmp(country->name, e->recorded.name) != 0 || !MATHS_ColorSame(country->color, e->recorded.color));
}

static bool editor_has_unsaved(const EDITOR* const e)
{
	return e->position != e->saved_position || editor_is_edited(e);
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
	MEMORY_PUSH(&e->steps, step);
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

static void editor_apply(EDITOR* const e, const editor_change* const change, const uint32_t value)
{
	const uint32_t width = e->scenario->width;
	
	switch (change->kind) {
		case (EDITOR_CHANGE_PIXEL): {
			SCENARIO_Paint(e->scenario, change->target % width, change->target / width, value);
		} break;
		
		case (EDITOR_CHANGE_OWNER): {
			SCENARIO_ProvinceSetOwner(e->scenario, change->target, value);
		} break;
		
		case (EDITOR_CHANGE_COUNTRY): {
			SCENARIO_CountrySet(e->scenario, change->target, e->values.array[value]);
		} break;
	}
}

static void editor_set_pixel(EDITOR* const e, const int x, const int y, const uint32_t province)
{
	const uint32_t before = MAP_ProvinceAtPixel(e->scenario->map, (uint32_t)x, (uint32_t)y);
	
	if (before == province) {
		return;
	}
	
	MEMORY_PUSH(&e->changes, (editor_change) {
		.kind = EDITOR_CHANGE_PIXEL,
		.target = (uint32_t)y * e->scenario->width + (uint32_t)x,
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
	
	if (owner != WORLD_NONE && SCENARIO_CountryCapital(e->scenario, owner) == WORLD_NONE) {
		editor_set_capital(e, owner, province);
	}
	
	MEMORY_PUSH(&e->changes, (editor_change) { .kind = EDITOR_CHANGE_OWNER, .target = province, .before = before, .after = owner });
	SCENARIO_ProvinceSetOwner(e->scenario, province, owner);
}

static void editor_set_country(EDITOR* const e, const uint32_t country, const WORLD_Country before, const WORLD_Country after)
{
	MEMORY_PUSH(&e->values, before);
	MEMORY_PUSH(&e->values, after);
	MEMORY_PUSH(&e->changes, (editor_change) {
		.kind = EDITOR_CHANGE_COUNTRY,
		.target = country,
		.before = e->values.count - 2u,
		.after = e->values.count - 1u,
	});
	SCENARIO_CountrySet(e->scenario, country, after);
}

static void editor_set_capital(EDITOR* const e, const uint32_t country, const uint32_t province)
{
	const WORLD_Country before = e->scenario->world->countries.array[country];
	WORLD_Country after = before;
	after.capital = province;
	editor_set_country(e, country, before, after);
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

static bool editor_resize_brush(EDITOR* const e, const bool has_mouse)
{
	const bool is_control = (input.modifiers & SDL_KMOD_CTRL) != 0;
	const float wheel = (is_control && has_mouse && e->is_open) ? input.wheel : 0.0f;
	const bool has_keys = !GUI_HasKeyboard(e->gui);
	const bool grows = wheel > 0.0f || (has_keys && input.keys_pressed[SDL_SCANCODE_RIGHTBRACKET]);
	const bool shrinks = wheel < 0.0f || (has_keys && input.keys_pressed[SDL_SCANCODE_LEFTBRACKET]);
	const float step = ceilf(e->brush_size / 10.0f);
	e->brush_size = MATHS_Clamp(e->brush_size + (grows ? step : 0.0f) - (shrinks ? step : 0.0f), 1.0f, EDITOR_BRUSH_MAXIMUM);
	return wheel != 0.0f;
}

static void editor_use_tool(EDITOR* const e, const MATHS_Vec2 point, const bool has_mouse)
{
	if (input.keys_pressed[SDL_SCANCODE_ESCAPE]) {
		editor_cancel_stroke(e);
	}
	
	if (has_mouse && (input.buttons_pressed & SDL_BUTTON_RMASK) != 0 && !e->stroke.is_active) {
		editor_pick(e, point);
	}
	
	if (has_mouse && (input.buttons_pressed & SDL_BUTTON_LMASK) != 0 && !e->stroke.is_active) {
		editor_start_stroke(e, point);
	}
	
	if (e->stroke.is_active) {
		editor_continue_stroke(e, point);
	}
	
	if (e->stroke.is_active && (input.buttons_held & SDL_BUTTON_LMASK) == 0) {
		editor_finish_stroke(e);
	}
}

static void editor_start_stroke(EDITOR* const e, const MATHS_Vec2 point)
{
	constexpr static char names[EDITOR_TOOL_COUNT][EDITOR_NAME_SIZE] = {
		"select", "brush stroke", "new province", "merge provinces", "cut province", "smooth borders", "assign provinces",
	};
	const bool is_shift = (input.modifiers & SDL_KMOD_SHIFT) != 0;
	const editor_pixel pixel = editor_pixel_of(point);
	const uint32_t province = editor_province_at(e, pixel.x, pixel.y);
	const bool paints_selected = e->tool == EDITOR_TOOL_BRUSH && (is_shift || e->uses_selected);
	editor_finish_edit(e);
	
	if (e->tool == EDITOR_TOOL_SELECT) {
		editor_pick(e, point);
		return;
	}
	
	if (paints_selected && e->scenario->selected == MAP_NONE) {
		editor_say(e, "Pick a province first: right-click one on the map.");
		return;
	}
	
	if (province == MAP_NONE && !paints_selected && (e->tool == EDITOR_TOOL_MERGE || (e->is_coast_locked && (e->tool == EDITOR_TOOL_BRUSH || e->tool == EDITOR_TOOL_NEW)))) {
		editor_say(e, (e->tool == EDITOR_TOOL_MERGE) ? "Start on the province that should grow." : "Start on land, or turn off \"Keep the coastline\" to change where land ends.");
		return;
	}
	
	editor_begin_step(e, names[e->tool]);
	e->stroke.is_active = true;
	e->stroke.tool = e->tool;
	e->stroke.province = paints_selected ? e->scenario->selected : province;
	e->stroke.country = e->country;
	e->stroke.last = point;
	e->stroke.smoothed = 0;
	e->path.count = 0;
	e->trail.count = 0;
	
	if (e->tool == EDITOR_TOOL_NEW) {
		const uint32_t owner = (province == MAP_NONE) ? e->country : editor_owner(e, province);
		e->stroke.province = SCENARIO_ProvinceCreate(e->scenario);
		editor_set_owner(e, e->stroke.province, owner);
	}
	
	if (e->stroke.province != MAP_NONE && e->tool != EDITOR_TOOL_SMOOTH && e->tool != EDITOR_TOOL_ASSIGN && e->tool != EDITOR_TOOL_CUT) {
		e->scenario->selected = e->stroke.province;
	}
}

static void editor_continue_stroke(EDITOR* const e, const MATHS_Vec2 point)
{
	const editor_pixel from = editor_pixel_of(e->stroke.last), to = editor_pixel_of(point);
	const uint64_t time = SDL_GetTicks();
	uint32_t i = 0;
	
	switch (e->stroke.tool) {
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
		case (EDITOR_TOOL_ASSIGN): {
			const uint32_t first = e->path.count;
			SCENARIO_Refresh(e->scenario);
			editor_collect_line(e, from, to);
			
			for (i = first; i < e->path.count; i++) {
				const editor_pixel pixel = e->path.array[i];
				const uint32_t province = editor_province_at(e, pixel.x, pixel.y);
				
				if (e->stroke.tool == EDITOR_TOOL_MERGE) {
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
			
			if (e->trail.count == 0 || MATHS_Vec2Distance(e->trail.array[e->trail.count - 1u], point) * MAP_Zoom(e->scenario->map) > 2.0f) {
				MEMORY_PUSH(&e->trail, point);
			}
		} break;
		
		default: break;
	}
	
	e->stroke.last = point;
}

static void editor_finish_stroke(EDITOR* const e)
{
	const editor_tool tool = e->stroke.tool;
	const bool paints = tool == EDITOR_TOOL_BRUSH || tool == EDITOR_TOOL_NEW || tool == EDITOR_TOOL_SMOOTH;
	
	if (!e->stroke.is_active) {
		return;
	}
	
	e->stroke.is_active = false;
	
	if (tool == EDITOR_TOOL_CUT) {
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
	
	editor_say(e, "Cancelled");
}

static void editor_pick(EDITOR* const e, const MATHS_Vec2 point)
{
	const editor_pixel pixel = editor_pixel_of(point);
	const uint32_t province = editor_province_at(e, pixel.x, pixel.y);
	e->scenario->selected = province;
	
	if (province != MAP_NONE) {
		e->country = editor_owner(e, province);
		e->reveals_country = true;
	}
}

static editor_pixel editor_pixel_of(const MATHS_Vec2 point)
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
			.x = (int)lroundf(MATHS_Lerp((float)from.x, (float)to.x, part)),
			.y = (int)lroundf(MATHS_Lerp((float)from.y, (float)to.y, part)),
		};
		const editor_pixel* const last = (e->path.count > 0) ? &e->path.array[e->path.count - 1u] : nullptr;
		
		if (last == nullptr || last->x != pixel.x || last->y != pixel.y) {
			MEMORY_PUSH(&e->path, pixel);
		}
	}
}

static void editor_collect_brush(EDITOR* const e, const MATHS_Vec2 from, const MATHS_Vec2 to)
{
	const editor_pixel a = editor_pixel_of(from), b = editor_pixel_of(to);
	const float radius = e->brush_size * 0.5f;
	const int reach = (int)radius + 1;
	const float dx = (float)(b.x - a.x), dy = (float)(b.y - a.y);
	const float length = dx * dx + dy * dy;
	const int width = (int)e->scenario->width, height = (int)e->scenario->height;
	int x = 0, y = 0, left = 0, top = 0, right = 0, bottom = 0;
	left = ((a.x < b.x) ? a.x : b.x) - reach;
	top = ((a.y < b.y) ? a.y : b.y) - reach;
	right = ((a.x > b.x) ? a.x : b.x) + reach;
	bottom = ((a.y > b.y) ? a.y : b.y) + reach;
	left = (left < 0) ? 0 : left;
	top = (top < 0) ? 0 : top;
	right = (right >= width) ? (width - 1) : right;
	bottom = (bottom >= height) ? (height - 1) : bottom;
	e->pixels.count = 0;
	
	for (y = top; y <= bottom; y++) {
		for (x = left; x <= right; x++) {
			const float px = (float)(x - a.x), py = (float)(y - a.y);
			const float part = (length > 0.0f) ? MATHS_Clamp((px * dx + py * dy) / length, 0.0f, 1.0f) : 0.0f;
			const float off_x = px - dx * part, off_y = py - dy * part;
			
			if (off_x * off_x + off_y * off_y <= radius * radius) {
				MEMORY_PUSH(&e->pixels, (editor_pixel) { .x = x, .y = y });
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
		MEMORY_PUSH(&e->labels, editor_smoothed(e, pixel, editor_province_at(e, pixel.x, pixel.y)));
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
	const uint32_t province = editor_province_at(e, pixel.x, pixel.y), owner = editor_owner(e, province);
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
	
	if (owner != WORLD_NONE && owner == editor_owner(e, e->stroke.province) && SCENARIO_CountryCapital(e->scenario, owner) == province) {
		editor_set_capital(e, owner, e->stroke.province);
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
	MEMORY_RESERVE(&e->labels);
	memset(e->labels.array, 0, e->labels.count * sizeof(uint32_t));
	MEMORY_PUSH(&e->pixels, start);
	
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
				MEMORY_PUSH(&e->pixels, next);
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
		editor_say(e, "Draw the cut across a province.");
		return;
	}
	
	editor_extend_cut(e, province);
	box = MAP_ProvinceGet(e->scenario->map, province)->box;
	width = box.right - box.left;
	e->labels.count = width * (box.bottom - box.top);
	MEMORY_RESERVE(&e->labels);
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
			e->scenario->selected = provinces[i];
			made++;
		}
	}
	
	if (made == 0) {
		editor_say(e, "Nothing was cut: the line has to cross the province from one side to the other.");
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
	
	editor_say(e, (made == 1) ? "Cut off 1 new province" : "Cut off %u new provinces", made);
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
		const MATHS_Vec2 along = MATHS_Vec2Normalize((MATHS_Vec2) { .x = (float)(tip.x - tail.x), .y = (float)(tip.y - tail.y) });
		float walked = 0.0f;
		
		while (walked < reach) {
			const editor_pixel pixel = { .x = tip.x + (int)lroundf(along.x * walked), .y = tip.y + (int)lroundf(along.y * walked) };
			
			if (editor_province_at(e, pixel.x, pixel.y) != province) {
				break;
			}
			
			MEMORY_PUSH(&e->path, pixel);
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
	MEMORY_PUSH(&e->pixels, start);
	
	for (i = 0; i < e->pixels.count; i++) {
		const editor_pixel pixel = e->pixels.array[i];
		
		for (side = 0; side < 4u; side++) {
			const editor_pixel next = { .x = pixel.x + editor_side_x[side], .y = pixel.y + editor_side_y[side] };
			
			if (editor_province_at(e, next.x, next.y) == province) {
				uint32_t* const mark = &e->labels.array[((uint32_t)next.y - box.top) * width + (uint32_t)next.x - box.left];
				
				if (*mark == 0) {
					*mark = label;
					MEMORY_PUSH(&e->pixels, next);
				}
			}
		}
	}
	
	return e->pixels.count;
}

static void editor_absorb_crumbs(EDITOR* const e)
{
	const uint32_t first = e->steps.array[e->steps.count - 1u].first, last = e->changes.count;
	const uint32_t width = e->scenario->width;
	uint32_t i = 0, side = 0;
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
		editor_say(e, "A province was painted over completely. Ctrl+Z brings it back.");
	}
}

static void editor_highlight(EDITOR* const e, const MATHS_Vec2 point, const bool has_mouse)
{
	MAP* const map = e->scenario->map;
	const uint32_t cut = (e->stroke.is_active && e->stroke.tool == EDITOR_TOOL_CUT) ? editor_cut_target(e) : MAP_NONE;
	uint32_t i = 0;
	
	for (i = 0; i < MAP_ProvinceCount(map) && e->listed != WORLD_NONE; i++) {
		if (editor_owner(e, i) == e->listed) {
			MAP_ProvinceHighlight(map, i, EDITOR_COLOR_LISTED);
		}
	}
	
	if (cut != MAP_NONE) {
		MAP_ProvinceHighlightBorder(map, cut, MATHS_COLOR_WHITE);
	}
	
	if (has_mouse) {
		editor_outline_tool(e, point);
	}
}

static void editor_outline_tool(EDITOR* const e, const MATHS_Vec2 point)
{
	const editor_pixel pixel = editor_pixel_of(point);
	const MATHS_Vec2 center = { .x = (float)pixel.x + 0.5f, .y = (float)pixel.y + 0.5f };
	const float zoom = MAP_Zoom(e->scenario->map), radius = fmaxf(e->brush_size * 0.5f, 3.0f / zoom) + 1.0f / zoom;
	const float turn = 6.2831853f / (float)EDITOR_CIRCLE_SIDES;
	const bool has_brush = e->tool == EDITOR_TOOL_BRUSH || e->tool == EDITOR_TOOL_NEW || e->tool == EDITOR_TOOL_SMOOTH;
	uint32_t i = 0;
	
	for (i = 0; i < EDITOR_CIRCLE_SIDES && has_brush; i++) {
		const float from = turn * (float)i, to = turn * (float)(i + 1u);
		const MATHS_Vec2 start = { .x = center.x + cosf(from) * radius, .y = center.y + sinf(from) * radius };
		const MATHS_Vec2 end = { .x = center.x + cosf(to) * radius, .y = center.y + sinf(to) * radius };
		editor_push_line(e, start, end);
	}
	
	for (i = 1; i < e->trail.count; i++) {
		editor_push_line(e, e->trail.array[i - 1u], e->trail.array[i]);
	}
}

static void editor_push_line(EDITOR* const e, const MATHS_Vec2 from, const MATHS_Vec2 to)
{
	uint32_t style = 0;
	
	for (style = 0; style < EDITOR_LINE_COUNT; style++) {
		MEMORY_PUSH(&e->lines, (GPU_Line) { .from = from, .to = to, .style = style });
	}
}

static void editor_start_save(EDITOR* const e, const char* const copy)
{
	char folder[EDITOR_FOLDER_SIZE] = { 0 };
	(void)editor_finish_save(e);
	snprintf(e->saving, sizeof(e->saving), "%s", copy);
	snprintf(folder, sizeof(folder), "%s/%s", e->copies, copy);
	
	if (copy[0] == '\0') {
		editor_back_up(e);
		snprintf(folder, sizeof(folder), "%s", e->folder);
	}
	
	e->autosaved_revision = e->revision;
	e->autosaved_at = SDL_GetTicks();
	e->saving_position = e->position;
	e->save = SCENARIO_SaveStart(e->scenario, folder);
}

static bool editor_finish_save(EDITOR* const e)
{
	char message[EDITOR_MESSAGE_SIZE] = { 0 };
	bool is_saved = true;
	
	if (e->save == nullptr) {
		return true;
	}
	
	is_saved = SCENARIO_SaveFinish(e->save, message, sizeof(message));
	e->save = nullptr;
	
	if (!is_saved) {
		editor_say(e, "Not saved! %s", message);
		fprintf(stderr, "%s\n", message);
		return false;
	}
	
	if (e->saving[0] == '\0') {
		e->saved_position = e->saving_position;
		editor_say(e, "Saved the map.");
	}
	
	else {
		editor_say(e, "Saved the copy \"%s\".", e->saving);
	}
	
	editor_find_copies(e);
	return true;
}

static void editor_back_up(EDITOR* const e)
{
	char folder[EDITOR_FOLDER_SIZE] = { 0 };
	SDL_Time now = 0;
	SDL_DateTime date = { .year = 0 };
	uint32_t i = 0;
	
	if (e->has_backup) {
		return;
	}
	
	SDL_GetCurrentTime(&now);
	SDL_TimeToDateTime(now, &date, true);
	snprintf(folder, sizeof(folder), "%s/before %04d-%02d-%02d %02d-%02d-%02d", e->copies, date.year, date.month, date.day, date.hour, date.minute, date.second);
	e->has_backup = SDL_CreateDirectory(folder);
	
	for (i = 0; i < SCENARIO_FILE_COUNT; i++) {
		char from[EDITOR_PATH_SIZE] = { 0 }, to[EDITOR_PATH_SIZE] = { 0 };
		snprintf(from, sizeof(from), "%s/%s", e->folder, SCENARIO_FILES[i]);
		snprintf(to, sizeof(to), "%s/%s", folder, SCENARIO_FILES[i]);
		e->has_backup = e->has_backup && (!SDL_GetPathInfo(from, nullptr) || SDL_CopyFile(from, to));
	}
	
	if (!e->has_backup) {
		editor_say(e, "No backup of the previous map: %s", SDL_GetError());
	}
}

static void editor_load(EDITOR* const e, const char* const copy)
{
	const bool is_main = copy[0] == '\0';
	char message[EDITOR_MESSAGE_SIZE] = { 0 }, folder[EDITOR_FOLDER_SIZE] = { 0 };
	snprintf(folder, sizeof(folder), "%s/%s", e->copies, copy);
	
	if (editor_has_unsaved(e)) {
		editor_start_save(e, EDITOR_BEFORE_LOADING);
	}
	
	if (!editor_finish_save(e)) {
		return;
	}
	
	if (!SCENARIO_Load(e->scenario, is_main ? e->folder : folder, message, sizeof(message))) {
		editor_say(e, "Not loaded! %s", message);
		return;
	}
	
	e->changes.count = 0;
	e->values.count = 0;
	e->steps.count = 0;
	e->position = 0;
	e->saved_position = is_main ? 0u : EDITOR_NONE;
	e->revision++;
	e->country = WORLD_NONE;
	editor_say(e, "Loaded %s. %s", is_main ? "the last save" : copy, message);
}

static void editor_find_copies(EDITOR* const e)
{
	int count = 0, i = 0;
	char** const entries = SDL_GlobDirectory(e->copies, "*", 0, &count);
	e->saved_copies.count = 0;
	e->chosen_copy = EDITOR_NONE;
	
	for (i = 0; entries != nullptr && i < count; i++) {
		char path[EDITOR_PATH_SIZE] = { 0 };
		snprintf(path, sizeof(path), "%s/%s/%s", e->copies, entries[i], SCENARIO_FILES[0]);
		
		if (strlen(entries[i]) < EDITOR_NAME_SIZE && SDL_GetPathInfo(path, nullptr)) {
			MEMORY_RESERVE(&e->saved_copies);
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

