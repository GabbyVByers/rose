
/*
 *   Source [ui.c]
 */

#include "ui.h"
#include "atlas.h"
#include <SDL3/SDL.h>
#include <assert.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static constexpr uint32_t UI_WINDOW_MAXIMUM = 16u;
static constexpr uint32_t UI_MEMORY_MAXIMUM = 64u;
static constexpr uint32_t UI_INITIAL_CAPACITY = 64u;
static constexpr uint32_t UI_NONE = UINT32_MAX;
static constexpr uint32_t UI_IMAGE_SAMPLES = 8u;
static constexpr size_t UI_TEXT_SIZE = 512u;
static constexpr size_t UI_TYPED_SIZE = 32u;
static constexpr size_t UI_HEX_SIZE = 8u;

static constexpr float UI_FONT_SIZE = 15.0f;
static constexpr float UI_MARGIN = 8.0f;
static constexpr float UI_FEATHER = 0.5f;
static constexpr float UI_SCROLL_ROWS = 3.0f;
static constexpr float UI_TOOLTIP_WIDTH = 300.0f;
static constexpr double UI_TOOLTIP_DELAY = 0.45;
static constexpr double UI_DOUBLE_CLICK_TIME = 0.35;
static constexpr double UI_CARET_PERIOD = 1.0;

static constexpr ROSE_Color UI_COLOR_PANEL = { .r = 0.085f, .g = 0.09f, .b = 0.115f, .a = 0.96f };
static constexpr ROSE_Color UI_COLOR_EDGE = { .r = 0.0f, .g = 0.0f, .b = 0.0f, .a = 0.55f };
static constexpr ROSE_Color UI_COLOR_TITLE = { .r = 0.135f, .g = 0.145f, .b = 0.185f, .a = 1.0f };
static constexpr ROSE_Color UI_COLOR_WIDGET = { .r = 0.175f, .g = 0.19f, .b = 0.24f, .a = 1.0f };
static constexpr ROSE_Color UI_COLOR_WIDGET_HOVERED = { .r = 0.235f, .g = 0.255f, .b = 0.325f, .a = 1.0f };
static constexpr ROSE_Color UI_COLOR_WIDGET_HELD = { .r = 0.3f, .g = 0.325f, .b = 0.41f, .a = 1.0f };
static constexpr ROSE_Color UI_COLOR_FIELD = { .r = 0.045f, .g = 0.05f, .b = 0.065f, .a = 1.0f };
static constexpr ROSE_Color UI_COLOR_ACCENT = { .r = 0.8f, .g = 0.235f, .b = 0.375f, .a = 1.0f };
static constexpr ROSE_Color UI_COLOR_ACCENT_HOVERED = { .r = 0.88f, .g = 0.31f, .b = 0.45f, .a = 1.0f };
static constexpr ROSE_Color UI_COLOR_SELECTION = { .r = 0.8f, .g = 0.235f, .b = 0.375f, .a = 0.45f };
static constexpr ROSE_Color UI_COLOR_LINE = { .r = 1.0f, .g = 1.0f, .b = 1.0f, .a = 0.08f };
static constexpr ROSE_Color UI_COLOR_TEXT = { .r = 0.91f, .g = 0.92f, .b = 0.95f, .a = 1.0f };
static constexpr ROSE_Color UI_COLOR_TEXT_FAINT = { .r = 0.57f, .g = 0.6f, .b = 0.68f, .a = 1.0f };
static constexpr ROSE_Color UI_COLOR_TEXT_DISABLED = { .r = 0.38f, .g = 0.4f, .b = 0.46f, .a = 1.0f };

typedef enum {
	UI_IMAGE_CORNER,
	UI_IMAGE_KNOB,
	UI_IMAGE_CLOSED,
	UI_IMAGE_OPEN,
	UI_IMAGE_CHECK,
	UI_IMAGE_COUNT,
} ui_image;

typedef enum {
	UI_OWNER_NONE,
	UI_OWNER_WINDOW,
	UI_OWNER_BACKGROUND,
} ui_owner;

typedef struct {
	float left;
	float top;
	float right;
	float bottom;
} ui_box;

typedef struct {
	ROSE_Vertex2D* array;
	uint32_t count;
	uint32_t capacity;
} ui_layer;

typedef struct {
	uint32_t id;
	ui_box box;
	float width;
	float height;
	float content_height;
	float scroll;
	bool is_right;
	bool is_bar;
	bool is_collapsed;
	bool is_shown;
	bool was_shown;
	ui_layer layer;
} ui_window;

typedef struct {
	uint32_t id;
	float value;
} ui_memory;

typedef struct {
	SDL_Keycode key;
	bool is_control;
	bool is_shift;
	char text[UI_TYPED_SIZE];
} ui_typed;

typedef struct {
	float hue;
	float saturation;
	float value;
} ui_hsv;

typedef struct {
	bool is_hovered;
	bool is_held;
	bool is_pressed;
	bool is_clicked;
} ui_state;

struct UI {
	ATLAS* atlas;
	ROSE_Shape* shape;
	SDL_Window* window;
	float scale;
	float line;
	float gap;
	float padding;
	ROSE_Vec2 screen;
	ui_layer background;
	ui_layer overlay;
	ui_layer composed;
	ui_layer drawn;
	ui_layer* layer;
	ui_window windows[UI_WINDOW_MAXIMUM];
	uint32_t order[UI_WINDOW_MAXIMUM];
	uint32_t window_count;
	uint32_t current;
	uint32_t hovered_window;
	ui_memory memory[UI_MEMORY_MAXIMUM];
	uint32_t memory_count;
	ROSE_Vec2 mouse;
	ROSE_Vec2 grab;
	float wheel;
	bool is_down;
	bool is_pressed;
	bool is_released;
	ui_owner owner;
	uint32_t active;
	uint32_t focused;
	uint32_t unfocused;
	bool is_focus_new;
	bool is_focus_seen;
	ui_box content;
	ui_box clip;
	float cursor;
	struct { uint32_t columns; uint32_t column; float top; float bottom; } row;
	struct { uint32_t id; ui_box box; ui_box clip; float row_height; float scroll; } list;
	struct { uint32_t id; uint32_t index; bool is_wanted; } reveal;
	struct { uint32_t id; bool is_hovered; } last;
	struct { uint32_t id; uint32_t next; double since; } hover;
	struct { uint32_t id; double time; } click;
	struct { size_t caret; size_t anchor; float scroll; bool is_changed; double since; char original[UI_TEXT_SIZE]; } text;
	struct { uint32_t id; ui_hsv hsv; ROSE_Color color; bool is_changed; char hex[UI_HEX_SIZE]; } picker;
	struct { ui_typed* array; uint32_t count; uint32_t capacity; } typed;
};

static void* ui_allocated(void*);
static void* ui_reserved(void*, uint32_t, uint32_t*, size_t);
static bool SDLCALL ui_watch(void*, SDL_Event*);
static ATLAS* ui_create_atlas(const char*, float);
static bool ui_image_covers(ui_image, float, float);
static float ui_segment_distance(float, float, ROSE_Vec2, ROSE_Vec2);
static uint32_t ui_id(const UI*, const char*);
static float* ui_remember(UI*, uint32_t, float);
static ui_window* ui_find_window(UI*, uint32_t, UI_WindowOptions);
static void ui_raise_window(UI*, uint32_t);
static void ui_place_window(UI*, ui_window*, UI_WindowOptions);
static void ui_drag_window(UI*, ui_window*, ui_box);
static void ui_find_hovered_window(UI*);
static ui_box ui_place(UI*, float);
static bool ui_contains(ui_box, ROSE_Vec2);
static ui_box ui_overlap(ui_box, ui_box);
static ui_box ui_inset(ui_box, float);
static float ui_width(ui_box);
static float ui_height(ui_box);
static ui_state ui_interact(UI*, uint32_t, ui_box);
static ROSE_Color ui_widget_color(ui_state);
static void ui_push_quad(UI*, ui_box, ROSE_Vec2, ROSE_Vec2, const ROSE_Color[4]);
static void ui_push_sloped_quad(UI*, const ROSE_Vec2[4], const ROSE_Color[4]);
static void ui_draw_box(UI*, ui_box, ROSE_Color);
static void ui_draw_gradient(UI*, ui_box, ROSE_Color, ROSE_Color, ROSE_Color, ROSE_Color);
static void ui_draw_round_box(UI*, ui_box, ROSE_Color);
static void ui_draw_image(UI*, ui_image, ROSE_Vec2, ROSE_Color);
static float ui_draw_text(UI*, ROSE_Vec2, const char*, size_t, ROSE_Color);
static void ui_draw_label(UI*, ui_box, const char*, ROSE_Color, float);
static float ui_draw_wrapped(UI*, ui_box, const char*, ROSE_Color, bool);
static size_t ui_fitting(const UI*, const char*, size_t, float);
static float ui_scroll_bar(UI*, uint32_t, ui_box, float, float, float);
static void ui_show_text(UI*, ROSE_Color, const char*, va_list);
static size_t ui_next(const char*, size_t);
static size_t ui_previous(const char*, size_t);
static size_t ui_text_position(const UI*, const char*, float);
static void ui_edit_text(UI*, char*, size_t);
static void ui_insert_text(UI*, char*, size_t, const char*);
static void ui_delete_selection(UI*, char*);
static ui_hsv ui_hsv_from(ROSE_Color, ui_hsv);
static ROSE_Color ui_hsv_color(ui_hsv);
static ROSE_Color ui_faded(ROSE_Color, float);
static bool ui_same_color(ROSE_Color, ROSE_Color);

/*
 *   API
 */

UI* UI_Create(const char* const font)
{
	UI* const ui = (UI*)ui_allocated(calloc(1, sizeof(*ui)));
	int window_count = 0;
	SDL_Window** const windows = SDL_GetWindows(&window_count);
	ui->window = (windows != nullptr && window_count > 0) ? windows[0] : nullptr;
	ui->scale = (ui->window != nullptr) ? ROSE_Clamp(SDL_GetWindowDisplayScale(ui->window), 1.0f, 3.0f) : 1.0f;
	SDL_free((void*)windows);
	ui->atlas = ui_create_atlas(font, ui->scale);
	ui->line = roundf(24.0f * ui->scale);
	ui->gap = roundf(5.0f * ui->scale);
	ui->padding = roundf(10.0f * ui->scale);
	ui->current = UI_NONE;
	ui->hovered_window = UI_NONE;
	ui->screen = ROSE_WindowSize();
	SDL_AddEventWatch(ui_watch, ui);
	return ui;
}

void UI_Destroy(UI* const ui)
{
	uint32_t i = 0;
	
	if (ui == nullptr) {
		return;
	}
	
	SDL_RemoveEventWatch(ui_watch, ui);
	
	for (i = 0; i < ui->window_count; i++) {
		free(ui->windows[i].layer.array);
	}
	
	ATLAS_Destroy(ui->atlas);
	ROSE_ShapeDestroy(ui->shape);
	free(ui->background.array);
	free(ui->overlay.array);
	free(ui->composed.array);
	free(ui->drawn.array);
	free(ui->typed.array);
	free(ui);
}

void UI_Begin(UI* const ui)
{
	const ROSE_Vec2 screen = ROSE_WindowSize();
	const bool is_any_down = ROSE_MousePressing(ROSE_MOUSE_LEFT) || ROSE_MousePressing(ROSE_MOUSE_MIDDLE) || ROSE_MousePressing(ROSE_MOUSE_RIGHT);
	const bool is_any_pressed = ROSE_MousePressed(ROSE_MOUSE_LEFT) || ROSE_MousePressed(ROSE_MOUSE_MIDDLE) || ROSE_MousePressed(ROSE_MOUSE_RIGHT);
	uint32_t i = 0;
	ui->mouse = ROSE_MousePosition();
	ui->is_down = ROSE_MousePressing(ROSE_MOUSE_LEFT);
	ui->is_pressed = ROSE_MousePressed(ROSE_MOUSE_LEFT);
	ui->is_released = ROSE_MouseReleased(ROSE_MOUSE_LEFT);
	ui->wheel = ROSE_MouseScroll();
	ui->unfocused = 0;
	ui->is_focus_seen = false;
	ui->hover.next = 0;
	ui->background.count = 0;
	ui->overlay.count = 0;
	ui->clip = (ui_box) { .left = 0.0f, .top = 0.0f, .right = screen.x, .bottom = screen.y };
	
	for (i = 0; i < ui->window_count; i++) {
		ui_window* const window = &ui->windows[i];
		window->was_shown = window->is_shown;
		window->is_shown = false;
		
		if (window->is_right) {
			window->box.left += screen.x - ui->screen.x;
			window->box.right += screen.x - ui->screen.x;
		}
	}
	
	ui->screen = screen;
	ui_find_hovered_window(ui);
	
	if (!is_any_down && !is_any_pressed) {
		ui->owner = UI_OWNER_NONE;
	}
	
	else if (ui->owner == UI_OWNER_NONE) {
		ui->owner = (ui->hovered_window != UI_NONE) ? UI_OWNER_WINDOW : UI_OWNER_BACKGROUND;
	}
	
	if (ui->is_pressed) {
		ui->unfocused = ui->focused;
		ui->focused = 0;
	}
	
	if (is_any_pressed && ui->hovered_window != UI_NONE) {
		ui_raise_window(ui, ui->hovered_window);
	}
}

void UI_End(UI* const ui)
{
	uint32_t i = 0;
	assert(ui->current == UI_NONE);
	
	if (!ui->is_down) {
		ui->active = 0;
	}
	
	if (!ui->is_focus_seen) {
		ui->focused = 0;
	}
	
	if (ui->hover.next != ui->hover.id) {
		ui->hover.id = ui->hover.next;
		ui->hover.since = ROSE_WindowTime();
	}
	
	ui->typed.count = 0;
	ui->composed.count = 0;
	ui->layer = &ui->composed;
	
	for (i = 0; i < ui->window_count + 2u; i++) {
		const bool is_window = i > 0 && i <= ui->window_count;
		const ui_window* const window = is_window ? &ui->windows[ui->order[i - 1u]] : nullptr;
		const ui_layer* const layer = is_window ? &window->layer : (i == 0) ? &ui->background : &ui->overlay;
		
		if (layer->count > 0 && (!is_window || window->is_shown)) {
			while (ui->composed.count + layer->count >= ui->composed.capacity) {
				const uint32_t capacity = ui->composed.capacity;
				ui->composed.array = (ROSE_Vertex2D*)ui_reserved(ui->composed.array, capacity, &ui->composed.capacity, sizeof(ROSE_Vertex2D));
			}
			
			memcpy(&ui->composed.array[ui->composed.count], layer->array, layer->count * sizeof(ROSE_Vertex2D));
			ui->composed.count += layer->count;
		}
	}
	
	if (ui->window != nullptr && SDL_TextInputActive(ui->window) != (ui->focused != 0)) {
		if (ui->focused != 0) {
			SDL_StartTextInput(ui->window);
		}
		
		else {
			SDL_StopTextInput(ui->window);
		}
	}
}

void UI_Draw(UI* const ui)
{
	const ROSE_Draw2D draw = {
		.scale = 1.0f,
		.color = ROSE_COLOR_WHITE,
		.texture = ATLAS_Texture(ui->atlas),
		.primitive = ROSE_TRIANGLES,
	};
	const uint32_t count = ui->composed.count;
	
	if (count == 0) {
		return;
	}
	
	if (count != ui->drawn.count || memcmp(ui->composed.array, ui->drawn.array, count * sizeof(ROSE_Vertex2D)) != 0) {
		const ui_layer drawn = ui->drawn;
		ui->drawn = ui->composed;
		ui->composed = drawn;
		
		if (ui->shape == nullptr) {
			ui->shape = ROSE_ShapeCreate(ui->drawn.array, count);
		}
		
		else {
			ROSE_ShapeUpdate(ui->shape, ui->drawn.array, count);
		}
	}
	
	ROSE_ShapeDraw(ui->shape, draw);
}

bool UI_HasMouse(const UI* const ui)
{
	return ui->owner == UI_OWNER_WINDOW || (ui->owner == UI_OWNER_NONE && ui->hovered_window != UI_NONE);
}

bool UI_HasKeyboard(const UI* const ui)
{
	return ui->focused != 0;
}

float UI_LineHeight(const UI* const ui)
{
	return ui->line;
}

bool UI_WindowBegin(UI* const ui, const char* const title, const UI_WindowOptions options)
{
	const uint32_t id = ui_id(ui, title);
	ui_window* const window = ui_find_window(ui, id, options);
	ui_box title_box = { .left = 0.0f };
	ui->current = (uint32_t)(window - ui->windows);
	ui_place_window(ui, window, options);
	window->is_shown = true;
	window->layer.count = 0;
	ui->layer = &window->layer;
	ui->clip = (ui_box) { .left = 0.0f, .top = 0.0f, .right = ui->screen.x, .bottom = ui->screen.y };
	title_box = window->box;
	title_box.bottom = options.is_bar ? title_box.top : (title_box.top + ui->line + ui->gap);
	
	if (!options.is_bar) {
		const ui_box label = { .left = title_box.left + ui->line, .top = title_box.top, .right = title_box.right - ui->padding, .bottom = title_box.bottom };
		const ROSE_Vec2 arrow = { .x = title_box.left + ui->line * 0.6f, .y = (title_box.top + title_box.bottom) * 0.5f };
		ui_drag_window(ui, window, title_box);
		ui_draw_round_box(ui, ui_inset(window->box, -1.0f), UI_COLOR_EDGE);
		ui_draw_round_box(ui, window->box, UI_COLOR_PANEL);
		ui_draw_round_box(ui, title_box, UI_COLOR_TITLE);
		ui_draw_image(ui, window->is_collapsed ? UI_IMAGE_CLOSED : UI_IMAGE_OPEN, arrow, UI_COLOR_TEXT_FAINT);
		ui_draw_label(ui, label, title, UI_COLOR_TEXT, 0.0f);
	}
	
	else {
		ui_draw_box(ui, window->box, UI_COLOR_PANEL);
	}
	
	ui->content = (ui_box) {
		.left = window->box.left + ui->padding,
		.top = title_box.bottom + (options.is_bar ? 0.0f : ui->padding),
		.right = window->box.right - ui->padding,
		.bottom = window->box.bottom - (options.is_bar ? 0.0f : ui->padding),
	};
	ui->clip = (ui_box) { .left = window->box.left, .top = title_box.bottom, .right = window->box.right, .bottom = window->box.bottom };
	ui->cursor = ui->content.top - window->scroll;
	ui->row.columns = 1;
	ui->row.column = 0;
	return !window->is_collapsed;
}

void UI_WindowEnd(UI* const ui)
{
	ui_window* const window = &ui->windows[ui->current];
	const float visible = ui_height(ui->content);
	
	if (ui->row.column > 0) {
		ui->cursor = ui->row.bottom + ui->gap;
	}
	
	if (!window->is_bar && !window->is_collapsed) {
		const uint32_t id = ui_id(ui, "#grip");
		const ui_box grip = { .left = window->box.right - ui->padding, .top = window->box.bottom - ui->padding, .right = window->box.right, .bottom = window->box.bottom };
		ui_state state = { .is_hovered = false };
		window->content_height = ui->cursor + window->scroll - ui->content.top - ui->gap;
		
		if (window->content_height > visible + 1.0f) {
			const ui_box bar = { .left = ui->content.right + ui->gap * 0.5f, .top = ui->content.top, .right = window->box.right - 1.0f, .bottom = ui->content.bottom };
			
			if (ui->hovered_window == ui->current) {
				window->scroll -= ui->wheel * ui->line * UI_SCROLL_ROWS;
				ui->wheel = 0.0f;
			}
			
			window->scroll = ui_scroll_bar(ui, ui_id(ui, "#scroll"), bar, window->scroll, visible, window->content_height);
		}
		
		else {
			window->scroll = 0.0f;
		}
		
		state = ui_interact(ui, id, grip);
		
		if (state.is_pressed) {
			ui->grab = (ROSE_Vec2) { .x = ui->mouse.x - window->box.right, .y = ui->mouse.y - window->box.bottom };
		}
		
		if (state.is_held) {
			window->width = fmaxf(ui->mouse.x - ui->grab.x - window->box.left, ui->line * 8.0f);
			window->height = (window->height > 0.0f) ? fmaxf(ui->mouse.y - ui->grab.y - window->box.top, ui->line * 8.0f) : 0.0f;
		}
		
		ui_draw_image(ui, UI_IMAGE_KNOB, (ROSE_Vec2) { .x = grip.right - ui->gap, .y = grip.bottom - ui->gap }, ui_faded(UI_COLOR_TEXT_FAINT, (state.is_hovered || state.is_held) ? 0.9f : 0.25f));
	}
	
	ui->current = UI_NONE;
	ui->clip = (ui_box) { .left = 0.0f, .top = 0.0f, .right = ui->screen.x, .bottom = ui->screen.y };
	ui->layer = &ui->overlay;
}

bool UI_Section(UI* const ui, const char* const title, const bool starts_open)
{
	const uint32_t id = ui_id(ui, title);
	float* const is_open = ui_remember(ui, id, starts_open ? 1.0f : 0.0f);
	const ui_box box = ui_place(ui, ui->line);
	const ui_state state = ui_interact(ui, id, box);
	const ui_box label = { .left = box.left + ui->line, .top = box.top, .right = box.right, .bottom = box.bottom };
	const ui_box line = { .left = box.left, .top = box.bottom - 1.0f, .right = box.right, .bottom = box.bottom };
	const ROSE_Vec2 arrow = { .x = box.left + ui->line * 0.35f, .y = (box.top + box.bottom) * 0.5f };
	
	if (state.is_clicked) {
		*is_open = 1.0f - *is_open;
	}
	
	ui_draw_box(ui, line, UI_COLOR_LINE);
	ui_draw_image(ui, (*is_open > 0.0f) ? UI_IMAGE_OPEN : UI_IMAGE_CLOSED, arrow, UI_COLOR_TEXT_FAINT);
	ui_draw_label(ui, label, title, state.is_hovered ? UI_COLOR_TEXT : UI_COLOR_TEXT_FAINT, 0.0f);
	return *is_open > 0.0f;
}

void UI_Columns(UI* const ui, const uint32_t count)
{
	assert(count > 0);
	
	if (ui->row.column > 0) {
		ui->cursor = ui->row.bottom + ui->gap;
	}
	
	ui->row.columns = count;
	ui->row.column = 0;
}

void UI_Gap(UI* const ui)
{
	ui->cursor += ui->gap;
}

void UI_Blank(UI* const ui)
{
	(void)ui_place(ui, ui->line);
}

void UI_Text(UI* const ui, const char* const format, ...)
{
	va_list arguments = { 0 };
	va_start(arguments, format);
	ui_show_text(ui, UI_COLOR_TEXT, format, arguments);
	va_end(arguments);
}

void UI_TextFaint(UI* const ui, const char* const format, ...)
{
	va_list arguments = { 0 };
	va_start(arguments, format);
	ui_show_text(ui, UI_COLOR_TEXT_FAINT, format, arguments);
	va_end(arguments);
}

void UI_TextColored(UI* const ui, const ROSE_Color color, const char* const format, ...)
{
	va_list arguments = { 0 };
	va_start(arguments, format);
	ui_show_text(ui, color, format, arguments);
	va_end(arguments);
}

void UI_TextRight(UI* const ui, const char* const format, ...)
{
	const ui_box box = ui_place(ui, ui->line * 0.8f);
	char text[UI_TEXT_SIZE] = { 0 };
	va_list arguments = { 0 };
	va_start(arguments, format);
	vsnprintf(text, sizeof(text), format, arguments);
	va_end(arguments);
	ui_draw_label(ui, box, text, UI_COLOR_TEXT_FAINT, 1.0f);
}

void UI_Swatch(UI* const ui, const ROSE_Color color, const char* const format, ...)
{
	const ui_box box = ui_place(ui, ui->line);
	const float size = roundf(ui->line * 0.65f);
	const float top = roundf((box.top + box.bottom - size) * 0.5f);
	const ui_box swatch = { .left = box.left, .top = top, .right = box.left + size, .bottom = top + size };
	const ui_box label = { .left = swatch.right + ui->gap * 1.5f, .top = box.top, .right = box.right, .bottom = box.bottom };
	char text[UI_TEXT_SIZE] = { 0 };
	va_list arguments = { 0 };
	va_start(arguments, format);
	vsnprintf(text, sizeof(text), format, arguments);
	va_end(arguments);
	ui_draw_box(ui, ui_inset(swatch, -1.0f), UI_COLOR_FIELD);
	ui_draw_box(ui, swatch, color);
	ui_draw_label(ui, label, text, UI_COLOR_TEXT, 0.0f);
}

bool UI_Button(UI* const ui, const char* const label, const bool is_enabled)
{
	const ui_box box = ui_place(ui, ui->line);
	const ui_state state = ui_interact(ui, ui_id(ui, label), box);
	ui_draw_round_box(ui, box, is_enabled ? ui_widget_color(state) : ui_faded(UI_COLOR_WIDGET, 0.5f));
	ui_draw_label(ui, box, label, is_enabled ? UI_COLOR_TEXT : UI_COLOR_TEXT_DISABLED, 0.5f);
	return is_enabled && state.is_clicked;
}

bool UI_Choice(UI* const ui, const char* const label, const char* const shortcut, const bool is_chosen)
{
	const ui_box box = ui_place(ui, ui->line);
	const ui_state state = ui_interact(ui, ui_id(ui, label), box);
	const ui_box inner = ui_inset(box, ui->gap);
	const ROSE_Color chosen_color = state.is_hovered ? UI_COLOR_ACCENT_HOVERED : UI_COLOR_ACCENT;
	ui_draw_round_box(ui, box, is_chosen ? chosen_color : ui_widget_color(state));
	ui_draw_label(ui, inner, label, UI_COLOR_TEXT, 0.0f);
	ui_draw_label(ui, inner, shortcut, is_chosen ? ui_faded(UI_COLOR_TEXT, 0.7f) : UI_COLOR_TEXT_FAINT, 1.0f);
	return state.is_clicked;
}

bool UI_Checkbox(UI* const ui, const char* const label, bool* const value)
{
	const ui_box box = ui_place(ui, ui->line);
	const ui_state state = ui_interact(ui, ui_id(ui, label), box);
	const float size = roundf(ui->line * 0.7f);
	const float top = roundf((box.top + box.bottom - size) * 0.5f);
	const ui_box square = { .left = box.left, .top = top, .right = box.left + size, .bottom = top + size };
	const ui_box text = { .left = square.right + ui->gap * 1.5f, .top = box.top, .right = box.right, .bottom = box.bottom };
	
	if (state.is_clicked) {
		*value = !*value;
	}
	
	ui_draw_round_box(ui, square, *value ? UI_COLOR_ACCENT : ui_widget_color(state));
	
	if (*value) {
		ui_draw_image(ui, UI_IMAGE_CHECK, (ROSE_Vec2) { .x = (square.left + square.right) * 0.5f, .y = (square.top + square.bottom) * 0.5f }, UI_COLOR_TEXT);
	}
	
	ui_draw_label(ui, text, label, UI_COLOR_TEXT, 0.0f);
	return state.is_clicked;
}

bool UI_Slider(UI* const ui, const char* const label, int* const value, const int minimum, const int maximum)
{
	const ui_box box = ui_place(ui, ui->line);
	const ui_state state = ui_interact(ui, ui_id(ui, label), box);
	const int before = *value;
	ui_box filled = box;
	char text[UI_TYPED_SIZE] = { 0 };
	
	if (state.is_held) {
		const float along = ROSE_Clamp((ui->mouse.x - box.left) / ui_width(box), 0.0f, 1.0f);
		*value = minimum + (int)roundf((float)(maximum - minimum) * along * along);
	}
	
	snprintf(text, sizeof(text), "%d", *value);
	filled.right = roundf(box.left + ui_width(box) * sqrtf(ROSE_Clamp((float)(*value - minimum) / (float)(maximum - minimum), 0.0f, 1.0f)));
	ui_draw_round_box(ui, box, ui_widget_color(state));
	ui_draw_round_box(ui, filled, ui_faded(UI_COLOR_ACCENT, state.is_held ? 0.9f : 0.7f));
	ui_draw_label(ui, ui_inset(box, ui->gap), label, UI_COLOR_TEXT, 0.0f);
	ui_draw_label(ui, ui_inset(box, ui->gap), text, UI_COLOR_TEXT, 1.0f);
	return *value != before;
}

void UI_InputFocus(UI* const ui, const char* const id)
{
	ui->focused = ui_id(ui, id);
	ui->is_focus_new = true;
	ui->is_focus_seen = true;
}

UI_Edit UI_Input(UI* const ui, const char* const id, const char* const hint, char* const buffer, const size_t size)
{
	const uint32_t key = ui_id(ui, id);
	const ui_box box = ui_place(ui, ui->line);
	const ui_box inner = { .left = box.left + ui->gap, .top = box.top, .right = box.right - ui->gap, .bottom = box.bottom };
	const ui_box clip = ui->clip;
	const ui_state state = ui_interact(ui, key, box);
	const float baseline = roundf((box.top + box.bottom + ATLAS_CapitalHeight(ui->atlas)) * 0.5f);
	UI_Edit edit = UI_UNCHANGED;
	ROSE_Vec2 at = { .x = inner.left, .y = baseline };
	
	if (state.is_pressed) {
		if (ui->unfocused != key) {
			ui->text.is_changed = false;
			ui->text.scroll = 0.0f;
			snprintf(ui->text.original, sizeof(ui->text.original), "%s", buffer);
		}
		
		ui->focused = key;
		ui->text.anchor = ui_text_position(ui, buffer, ui->mouse.x - inner.left + ui->text.scroll);
	}
	
	if (ui->focused == key && ui->is_focus_new) {
		ui->text.is_changed = false;
		ui->text.scroll = 0.0f;
		ui->text.anchor = 0;
		ui->text.caret = strlen(buffer);
		ui->text.since = ROSE_WindowTime();
		snprintf(ui->text.original, sizeof(ui->text.original), "%s", buffer);
		ui->is_focus_new = false;
	}
	
	if (ui->focused == key) {
		const bool was_changed = ui->text.is_changed;
		ui->is_focus_seen = true;
		ui->text.is_changed = false;
		
		if (state.is_held) {
			ui->text.caret = ui_text_position(ui, buffer, ui->mouse.x - inner.left + ui->text.scroll);
			ui->text.since = ROSE_WindowTime();
		}
		
		ui_edit_text(ui, buffer, size);
		edit = ui->text.is_changed ? UI_CHANGING : UI_UNCHANGED;
		ui->text.is_changed = ui->text.is_changed || was_changed;
	}
	
	if ((ui->focused != key && ui->unfocused == key) && ui->text.is_changed) {
		ui->text.is_changed = false;
		edit = UI_CHANGED;
	}
	
	ui_draw_round_box(ui, ui_inset(box, -1.0f), (ui->focused == key) ? UI_COLOR_ACCENT : ui_faded(UI_COLOR_WIDGET_HOVERED, state.is_hovered ? 1.0f : 0.7f));
	ui_draw_round_box(ui, box, UI_COLOR_FIELD);
	ui->clip = ui_overlap(clip, inner);
	
	if (ui->focused == key) {
		const float caret = ATLAS_TextWidth(ui->atlas, buffer, ui->text.caret);
		const float anchor = ATLAS_TextWidth(ui->atlas, buffer, ui->text.anchor);
		const double phase = fmod(ROSE_WindowTime() - ui->text.since, UI_CARET_PERIOD);
		ui_box selection = { .left = 0.0f, .top = box.top + ui->gap * 0.8f, .right = 0.0f, .bottom = box.bottom - ui->gap * 0.8f };
		ui->text.scroll = ROSE_Clamp(ui->text.scroll, caret - ui_width(inner) + 2.0f, caret);
		ui->text.scroll = fmaxf(ui->text.scroll, 0.0f);
		at.x = roundf(inner.left - ui->text.scroll);
		selection.left = at.x + fminf(caret, anchor);
		selection.right = at.x + fmaxf(caret, anchor);
		ui_draw_box(ui, selection, UI_COLOR_SELECTION);
		selection.left = roundf(at.x + caret);
		selection.right = selection.left + ceilf(ui->scale);
		
		if (phase < UI_CARET_PERIOD * 0.6) {
			ui_draw_box(ui, selection, UI_COLOR_TEXT);
		}
	}
	
	if (buffer[0] == '\0') {
		(void)ui_draw_text(ui, at, hint, strlen(hint), UI_COLOR_TEXT_DISABLED);
	}
	
	(void)ui_draw_text(ui, at, buffer, strlen(buffer), UI_COLOR_TEXT);
	ui->clip = clip;
	return edit;
}

UI_Edit UI_ColorPicker(UI* const ui, const char* const id, ROSE_Color* const color)
{
	const uint32_t key = ui_id(ui, id);
	const ui_box box = ui_place(ui, ui->line * 5.0f);
	const float bar_width = roundf(ui->line * 0.75f);
	const ui_box square = { .left = box.left, .top = box.top, .right = box.right - bar_width - ui->gap, .bottom = box.bottom };
	const ui_box bar = { .left = box.right - bar_width, .top = box.top, .right = box.right, .bottom = box.bottom };
	const ui_state square_state = ui_interact(ui, key ^ 1u, square);
	const ui_state bar_state = ui_interact(ui, key ^ 2u, bar);
	const ROSE_Color before = *color;
	UI_Edit edit = UI_UNCHANGED, hex_edit = UI_UNCHANGED;
	ui_hsv hsv = { .hue = 0.0f };
	ROSE_Vec2 knob = { .x = 0.0f };
	unsigned red = 0, green = 0, blue = 0;
	uint32_t i = 0;
	char hex_id[UI_TYPED_SIZE] = { 0 };
	
	if (ui->picker.id != key || !ui_same_color(ui->picker.color, *color)) {
		ui->picker.hsv = ui_hsv_from(*color, ui->picker.hsv);
		ui->picker.color = *color;
		ui->picker.id = key;
		snprintf(ui->picker.hex, sizeof(ui->picker.hex), "%02X%02X%02X",
			(unsigned)lroundf(color->r * 255.0f), (unsigned)lroundf(color->g * 255.0f), (unsigned)lroundf(color->b * 255.0f));
	}
	
	hsv = ui->picker.hsv;
	
	if (square_state.is_held) {
		hsv.saturation = ROSE_Clamp((ui->mouse.x - square.left) / ui_width(square), 0.0f, 1.0f);
		hsv.value = 1.0f - ROSE_Clamp((ui->mouse.y - square.top) / ui_height(square), 0.0f, 1.0f);
	}
	
	if (bar_state.is_held) {
		hsv.hue = ROSE_Clamp((ui->mouse.y - bar.top) / ui_height(bar), 0.0f, 0.999f);
	}
	
	if (square_state.is_held || bar_state.is_held) {
		*color = ui_hsv_color(hsv);
		ui->picker.hsv = hsv;
	}
	
	ui_draw_gradient(ui, square, ROSE_COLOR_WHITE, ui_hsv_color((ui_hsv) { .hue = hsv.hue, .saturation = 1.0f, .value = 1.0f }),
		ROSE_COLOR_WHITE, ui_hsv_color((ui_hsv) { .hue = hsv.hue, .saturation = 1.0f, .value = 1.0f }));
	ui_draw_gradient(ui, square, ui_faded(ROSE_COLOR_BLACK, 0.0f), ui_faded(ROSE_COLOR_BLACK, 0.0f), ROSE_COLOR_BLACK, ROSE_COLOR_BLACK);
	
	for (i = 0; i < 6u; i++) {
		const float height = ui_height(bar) / 6.0f;
		const ui_box part = { .left = bar.left, .top = bar.top + height * (float)i, .right = bar.right, .bottom = bar.top + height * (float)(i + 1u) };
		const ROSE_Color from = ui_hsv_color((ui_hsv) { .hue = (float)i / 6.0f, .saturation = 1.0f, .value = 1.0f });
		const ROSE_Color to = ui_hsv_color((ui_hsv) { .hue = (float)(i + 1u) / 6.0f, .saturation = 1.0f, .value = 1.0f });
		ui_draw_gradient(ui, part, from, from, to, to);
	}
	
	knob = (ROSE_Vec2) { .x = square.left + hsv.saturation * ui_width(square), .y = square.top + (1.0f - hsv.value) * ui_height(square) };
	ui_draw_image(ui, UI_IMAGE_CORNER, (ROSE_Vec2) { .x = knob.x + 1.0f, .y = knob.y + 1.0f }, ROSE_COLOR_BLACK);
	ui_draw_image(ui, UI_IMAGE_CORNER, knob, ROSE_COLOR_WHITE);
	knob = (ROSE_Vec2) { .x = 0.0f, .y = roundf(bar.top + hsv.hue * ui_height(bar)) };
	ui_draw_box(ui, (ui_box) { .left = bar.left - 1.0f, .top = knob.y - 2.0f, .right = bar.right + 1.0f, .bottom = knob.y + 2.0f }, ROSE_COLOR_BLACK);
	ui_draw_box(ui, (ui_box) { .left = bar.left, .top = knob.y - 1.0f, .right = bar.right, .bottom = knob.y + 1.0f }, ROSE_COLOR_WHITE);
	UI_Columns(ui, 2);
	UI_Swatch(ui, *color, "#");
	snprintf(hex_id, sizeof(hex_id), "#hex%u", key);
	hex_edit = UI_Input(ui, hex_id, "RRGGBB", ui->picker.hex, 7u);
	
	if (hex_edit != UI_UNCHANGED && strlen(ui->picker.hex) == 6u && sscanf(ui->picker.hex, "%2x%2x%2x", &red, &green, &blue) == 3) {
		*color = ROSE_COLOR_RGBA(red, green, blue, 255);
		ui->picker.hsv = ui_hsv_from(*color, ui->picker.hsv);
		ui->picker.color = *color;
		ui->picker.is_changed = true;
	}
	
	if (!ui_same_color(before, *color)) {
		ui->picker.color = *color;
		ui->picker.is_changed = true;
		edit = UI_CHANGING;
		
		if (hex_edit == UI_UNCHANGED) {
			snprintf(ui->picker.hex, sizeof(ui->picker.hex), "%02X%02X%02X",
				(unsigned)lroundf(color->r * 255.0f), (unsigned)lroundf(color->g * 255.0f), (unsigned)lroundf(color->b * 255.0f));
		}
	}
	
	if (ui->picker.is_changed && (hex_edit == UI_CHANGED || ((square_state.is_held || bar_state.is_held) && ui->is_released))) {
		ui->picker.is_changed = false;
		edit = UI_CHANGED;
	}
	
	return edit;
}

void UI_ListReveal(UI* const ui, const char* const id, const uint32_t index)
{
	ui->reveal.id = ui_id(ui, id);
	ui->reveal.index = index;
	ui->reveal.is_wanted = true;
}

void UI_ListBegin(UI* const ui, const char* const id, const uint32_t count, uint32_t* const out_first, uint32_t* const out_last)
{
	const uint32_t key = ui_id(ui, id);
	const ui_window* const window = &ui->windows[ui->current];
	const float row_height = ui->line;
	const float left_over = ui->content.bottom - ui->cursor;
	const float height = (window->height > 0.0f) ? fmaxf(left_over, row_height * 3.0f) : row_height * 10.0f;
	const ui_box box = ui_place(ui, floorf(height));
	const ui_box bar = { .left = box.right - ui->gap * 1.6f, .top = box.top, .right = box.right, .bottom = box.bottom };
	const ui_box inner = ui_inset(box, 1.0f);
	const float total = row_height * (float)count, visible = ui_height(inner);
	float* const memory = ui_remember(ui, key, 0.0f);
	float scroll = *memory;
	ui_draw_round_box(ui, box, UI_COLOR_FIELD);
	
	if (ui->hovered_window == ui->current && ui_contains(box, ui->mouse)) {
		scroll -= ui->wheel * row_height * UI_SCROLL_ROWS;
		ui->wheel = 0.0f;
	}
	
	if (ui->reveal.is_wanted && ui->reveal.id == key) {
		const float top = row_height * (float)ui->reveal.index;
		scroll = (top < scroll || top + row_height > scroll + visible) ? (top - (visible - row_height) * 0.5f) : scroll;
		ui->reveal.is_wanted = false;
	}
	
	scroll = roundf(ui_scroll_bar(ui, key ^ 1u, bar, scroll, visible, total));
	*memory = scroll;
	ui->list.id = key;
	ui->list.box = inner;
	ui->list.box.right = (total > visible) ? bar.left : inner.right;
	ui->list.clip = ui->clip;
	ui->list.row_height = row_height;
	ui->list.scroll = scroll;
	ui->clip = ui_overlap(ui->clip, ui->list.box);
	*out_first = (uint32_t)fmaxf(floorf(scroll / row_height), 0.0f);
	*out_last = *out_first + (uint32_t)ceilf(visible / row_height) + 1u;
	*out_last = (*out_last < count) ? *out_last : count;
	*out_first = (*out_first < *out_last) ? *out_first : *out_last;
}

UI_RowState UI_ListRow(UI* const ui, const uint32_t index, const UI_RowOptions options)
{
	const uint32_t id = (ui->list.id ^ (index + 1u) * 0x9E3779B1u) | 1u;
	const float top = ui->list.box.top + ui->list.row_height * (float)index - ui->list.scroll;
	const ui_box box = { .left = ui->list.box.left, .top = top, .right = ui->list.box.right, .bottom = top + ui->list.row_height };
	const ui_state state = ui_interact(ui, id, box);
	const float detail_width = (options.detail != nullptr) ? ATLAS_TextWidth(ui->atlas, options.detail, strlen(options.detail)) : 0.0f;
	ui_box label = ui_inset(box, ui->gap);
	UI_RowState row = { .is_clicked = state.is_clicked, .is_hovered = state.is_hovered };
	
	if (state.is_clicked) {
		row.is_double_clicked = ui->click.id == id && ROSE_WindowTime() - ui->click.time < UI_DOUBLE_CLICK_TIME;
		ui->click.id = id;
		ui->click.time = ROSE_WindowTime();
	}
	
	if (options.is_chosen || state.is_hovered) {
		ui_draw_box(ui, box, options.is_chosen ? UI_COLOR_ACCENT : UI_COLOR_WIDGET);
	}
	
	if (options.swatch != nullptr) {
		const float size = roundf(ui->line * 0.55f);
		const float swatch_top = roundf((box.top + box.bottom - size) * 0.5f);
		const ui_box swatch = { .left = label.left, .top = swatch_top, .right = label.left + size, .bottom = swatch_top + size };
		ui_draw_box(ui, ui_inset(swatch, -1.0f), UI_COLOR_FIELD);
		ui_draw_box(ui, swatch, *options.swatch);
		label.left = swatch.right + ui->gap * 1.5f;
	}
	
	if (options.detail != nullptr) {
		ui_draw_label(ui, label, options.detail, options.is_chosen ? ui_faded(UI_COLOR_TEXT, 0.75f) : UI_COLOR_TEXT_FAINT, 1.0f);
	}
	
	label.right -= detail_width + ui->gap;
	ui_draw_label(ui, label, options.text, (options.is_faint && !options.is_chosen) ? UI_COLOR_TEXT_FAINT : UI_COLOR_TEXT, 0.0f);
	return row;
}

void UI_ListEnd(UI* const ui)
{
	ui->clip = ui->list.clip;
}

void UI_Tooltip(UI* const ui, const char* const format, ...)
{
	const bool has_waited = ui->hover.id == ui->last.id && ROSE_WindowTime() - ui->hover.since > UI_TOOLTIP_DELAY;
	const ui_box clip = ui->clip;
	ui_layer* const layer = ui->layer;
	char text[UI_TEXT_SIZE] = { 0 };
	va_list arguments = { 0 };
	ui_box box = { .left = 0.0f, .top = 0.0f, .right = UI_TOOLTIP_WIDTH * ui->scale, .bottom = 0.0f };
	float height = 0.0f, width = 0.0f, x = 0.0f, y = 0.0f;
	
	if (!ui->last.is_hovered || !has_waited || ui->active != 0) {
		return;
	}
	
	va_start(arguments, format);
	vsnprintf(text, sizeof(text), format, arguments);
	va_end(arguments);
	ui->layer = &ui->overlay;
	ui->overlay.count = 0;
	ui->clip = (ui_box) { .left = 0.0f, .top = 0.0f, .right = ui->screen.x, .bottom = ui->screen.y };
	height = ui_draw_wrapped(ui, box, text, UI_COLOR_TEXT, false);
	width = fminf(ATLAS_TextWidth(ui->atlas, text, strlen(text)), ui_width(box)) + ui->padding * 2.0f + 2.0f;
	x = roundf(ROSE_Clamp(ui->mouse.x + ui->line * 0.6f, 0.0f, fmaxf(ui->screen.x - width, 0.0f)));
	y = roundf(ui->mouse.y + ui->line);
	y = (y + height + ui->gap * 2.0f > ui->screen.y) ? roundf(ui->mouse.y - height - ui->gap * 4.0f) : y;
	box = (ui_box) { .left = x, .top = y, .right = ceilf(x + width), .bottom = ceilf(y + height + ui->gap * 2.0f) };
	ui_draw_round_box(ui, ui_inset(box, -1.0f), UI_COLOR_WIDGET_HELD);
	ui_draw_round_box(ui, box, UI_COLOR_FIELD);
	box.left += ui->padding;
	box.top += ui->gap;
	box.right -= ui->padding;
	(void)ui_draw_wrapped(ui, box, text, UI_COLOR_TEXT, true);
	ui->layer = layer;
	ui->clip = clip;
}

void UI_BackgroundLine(UI* const ui, const ROSE_Vec2 from, const ROSE_Vec2 to, const float thickness, const ROSE_Color color)
{
	const ROSE_Vec2 along = ROSE_Vec2Normalize(ROSE_Vec2Sub(to, from));
	const ROSE_Vec2 side = { .x = -along.y, .y = along.x };
	const float inner = fmaxf(thickness * 0.5f - UI_FEATHER, 0.0f), outer = thickness * 0.5f + UI_FEATHER;
	const float reach[4] = { -outer, -inner, inner, outer };
	const ROSE_Color colors[4] = { ui_faded(color, 0.0f), color, color, ui_faded(color, 0.0f) };
	ui_layer* const layer = ui->layer;
	uint32_t i = 0;
	ui->layer = &ui->background;
	
	for (i = 0; i < 3u; i++) {
		const ROSE_Vec2 near = ROSE_Vec2Scale(side, reach[i]), far = ROSE_Vec2Scale(side, reach[i + 1u]);
		const ROSE_Vec2 corners[4] = { ROSE_Vec2Add(from, near), ROSE_Vec2Add(to, near), ROSE_Vec2Add(to, far), ROSE_Vec2Add(from, far) };
		const ROSE_Color corner_colors[4] = { colors[i], colors[i], colors[i + 1u], colors[i + 1u] };
		ui_push_sloped_quad(ui, corners, corner_colors);
	}
	
	ui->layer = layer;
}

void UI_BackgroundCircle(UI* const ui, const ROSE_Vec2 center, const float radius, const float thickness, const ROSE_Color color)
{
	const uint32_t count = (uint32_t)ROSE_Clamp(radius, 12.0f, 128.0f);
	const float inner = fmaxf(thickness * 0.5f - UI_FEATHER, 0.0f), outer = thickness * 0.5f + UI_FEATHER;
	const float reach[4] = { fmaxf(radius - outer, 0.0f), fmaxf(radius - inner, 0.0f), radius + inner, radius + outer };
	const ROSE_Color colors[4] = { ui_faded(color, 0.0f), color, color, ui_faded(color, 0.0f) };
	const float turn = 6.2831853f / (float)count;
	ui_layer* const layer = ui->layer;
	uint32_t i = 0, k = 0;
	ui->layer = &ui->background;
	
	for (k = 0; k < count; k++) {
		const ROSE_Vec2 from = { .x = cosf(turn * (float)k), .y = sinf(turn * (float)k) };
		const ROSE_Vec2 to = { .x = cosf(turn * (float)(k + 1u)), .y = sinf(turn * (float)(k + 1u)) };
		
		for (i = 0; i < 3u; i++) {
			const ROSE_Vec2 corners[4] = {
				ROSE_Vec2Add(center, ROSE_Vec2Scale(from, reach[i])),
				ROSE_Vec2Add(center, ROSE_Vec2Scale(to, reach[i])),
				ROSE_Vec2Add(center, ROSE_Vec2Scale(to, reach[i + 1u])),
				ROSE_Vec2Add(center, ROSE_Vec2Scale(from, reach[i + 1u])),
			};
			const ROSE_Color corner_colors[4] = { colors[i], colors[i], colors[i + 1u], colors[i + 1u] };
			ui_push_sloped_quad(ui, corners, corner_colors);
		}
	}
	
	ui->layer = layer;
}

/*
 *   Internal
 */

static void* ui_allocated(void* const memory)
{
	if (memory == nullptr) {
		fputs("out of memory\n", stderr);
		exit(EXIT_FAILURE);
	}
	
	return memory;
}

static void* ui_reserved(void* const items, const uint32_t count, uint32_t* const capacity, const size_t size)
{
	if (count < *capacity) {
		return items;
	}
	
	while (count >= *capacity) {
		*capacity = (*capacity > 0) ? (*capacity * 2u) : UI_INITIAL_CAPACITY;
	}
	
	return ui_allocated(realloc(items, *capacity * size));
}

static bool SDLCALL ui_watch(void* const data, SDL_Event* const event)
{
	UI* const ui = (UI*)data;
	ui_typed typed = { .key = SDLK_UNKNOWN };
	
	if (event->type != SDL_EVENT_TEXT_INPUT && event->type != SDL_EVENT_KEY_DOWN) {
		return true;
	}
	
	if (event->type == SDL_EVENT_TEXT_INPUT) {
		snprintf(typed.text, sizeof(typed.text), "%s", event->text.text);
	}
	
	else {
		typed.key = event->key.key;
		typed.is_control = (event->key.mod & SDL_KMOD_CTRL) != 0;
		typed.is_shift = (event->key.mod & SDL_KMOD_SHIFT) != 0;
	}
	
	ui->typed.array = (ui_typed*)ui_reserved(ui->typed.array, ui->typed.count, &ui->typed.capacity, sizeof(typed));
	ui->typed.array[ui->typed.count] = typed;
	ui->typed.count++;
	return true;
}

static ATLAS* ui_create_atlas(const char* const font, const float scale)
{
	static constexpr float sizes[UI_IMAGE_COUNT] = { 8.0f, 5.0f, 9.0f, 9.0f, 12.0f };
	ATLAS_Image images[UI_IMAGE_COUNT] = { [0] = { .width = 0 } };
	uint8_t* coverages[UI_IMAGE_COUNT] = { 0 };
	ATLAS* atlas = nullptr;
	uint32_t i = 0;
	
	for (i = 0; i < UI_IMAGE_COUNT; i++) {
		const uint32_t size = (uint32_t)lroundf(sizes[i] * scale * 0.5f) * 2u;
		uint32_t x = 0, y = 0, k = 0;
		coverages[i] = (uint8_t*)ui_allocated(malloc((size_t)size * (size_t)size));
		images[i] = (ATLAS_Image) { .width = size, .height = size, .coverage = coverages[i] };
		
		for (y = 0; y < size; y++) {
			for (x = 0; x < size; x++) {
				uint32_t covered = 0;
				
				for (k = 0; k < UI_IMAGE_SAMPLES * UI_IMAGE_SAMPLES; k++) {
					const float sample_x = (float)x + ((float)(k % UI_IMAGE_SAMPLES) + 0.5f) / (float)UI_IMAGE_SAMPLES;
					const float sample_y = (float)y + ((float)(k / UI_IMAGE_SAMPLES) + 0.5f) / (float)UI_IMAGE_SAMPLES;
					covered += ui_image_covers((ui_image)i, sample_x / (float)size, sample_y / (float)size) ? 1u : 0u;
				}
				
				coverages[i][y * size + x] = (uint8_t)(covered * 255u / (UI_IMAGE_SAMPLES * UI_IMAGE_SAMPLES));
			}
		}
	}
	
	atlas = ATLAS_Create((ATLAS_Options) {
		.font = font,
		.size = roundf(UI_FONT_SIZE * scale),
		.images = images,
		.image_count = UI_IMAGE_COUNT,
	});
	
	for (i = 0; i < UI_IMAGE_COUNT; i++) {
		free(coverages[i]);
	}
	
	return atlas;
}

static bool ui_image_covers(const ui_image image, const float x, const float y)
{
	static constexpr ROSE_Vec2 check[3] = { { .x = 0.14f, .y = 0.52f }, { .x = 0.4f, .y = 0.78f }, { .x = 0.88f, .y = 0.24f } };
	
	switch (image) {
		case (UI_IMAGE_CLOSED): {
			return x > 0.2f && x < 0.9f && fabsf(y - 0.5f) < (0.9f - x) * 0.64f;
		} break;
		
		case (UI_IMAGE_OPEN): {
			return y > 0.2f && y < 0.9f && fabsf(x - 0.5f) < (0.9f - y) * 0.64f;
		} break;
		
		case (UI_IMAGE_CHECK): {
			return fminf(ui_segment_distance(x, y, check[0], check[1]), ui_segment_distance(x, y, check[1], check[2])) < 0.09f;
		} break;
		
		default: return hypotf(x - 0.5f, y - 0.5f) <= 0.5f;
	}
}

static float ui_segment_distance(const float x, const float y, const ROSE_Vec2 from, const ROSE_Vec2 to)
{
	const ROSE_Vec2 point = { .x = x - from.x, .y = y - from.y };
	const ROSE_Vec2 along = ROSE_Vec2Sub(to, from);
	const float part = ROSE_Clamp(ROSE_Vec2Dot(point, along) / ROSE_Vec2Dot(along, along), 0.0f, 1.0f);
	return ROSE_Vec2Distance(point, ROSE_Vec2Scale(along, part));
}

static uint32_t ui_id(const UI* const ui, const char* const label)
{
	uint32_t hash = (ui->current == UI_NONE) ? 2166136261u : ui->windows[ui->current].id;
	size_t i = 0;
	
	for (i = 0; label[i] != '\0'; i++) {
		hash = (hash ^ (uint8_t)label[i]) * 16777619u;
	}
	
	return (hash == 0) ? 1u : hash;
}

static float* ui_remember(UI* const ui, const uint32_t id, const float initial)
{
	uint32_t i = 0;
	
	for (i = 0; i < ui->memory_count; i++) {
		if (ui->memory[i].id == id) {
			return &ui->memory[i].value;
		}
	}
	
	assert(ui->memory_count < UI_MEMORY_MAXIMUM);
	ui->memory[i] = (ui_memory) { .id = id, .value = initial };
	ui->memory_count++;
	return &ui->memory[i].value;
}

static ui_window* ui_find_window(UI* const ui, const uint32_t id, const UI_WindowOptions options)
{
	const float width = roundf(options.width * ui->scale);
	const ROSE_Vec2 position = ROSE_Vec2Scale(options.position, ui->scale);
	ui_window* window = nullptr;
	uint32_t i = 0;
	
	for (i = 0; i < ui->window_count; i++) {
		if (ui->windows[i].id == id) {
			return &ui->windows[i];
		}
	}
	
	assert(ui->window_count < UI_WINDOW_MAXIMUM);
	window = &ui->windows[ui->window_count];
	ui->order[ui->window_count] = ui->window_count;
	ui->window_count++;
	*window = (ui_window) {
		.id = id,
		.box = { .left = roundf(options.is_right ? (ui->screen.x - width - position.x) : position.x), .top = roundf(position.y) },
		.width = width,
		.height = roundf(options.height * ui->scale),
		.is_right = options.is_right,
		.is_bar = options.is_bar,
	};
	return window;
}

static void ui_raise_window(UI* const ui, const uint32_t window)
{
	uint32_t i = 0;
	
	while (ui->order[i] != window) {
		i++;
	}
	
	while (i + 1u < ui->window_count) {
		ui->order[i] = ui->order[i + 1u];
		i++;
	}
	
	ui->order[i] = window;
}

static void ui_place_window(UI* const ui, ui_window* const window, const UI_WindowOptions options)
{
	const float title = ui->line + ui->gap;
	float height = title;
	
	if (options.is_bar) {
		height = ui->line + ui->gap;
		window->box = (ui_box) { .left = 0.0f, .top = ui->screen.y - height, .right = ui->screen.x, .bottom = ui->screen.y };
		return;
	}
	
	window->box.left = roundf(ROSE_Clamp(window->box.left, ui->line * 3.0f - window->width, fmaxf(ui->screen.x - ui->line * 3.0f, 0.0f)));
	window->box.top = roundf(ROSE_Clamp(window->box.top, 0.0f, fmaxf(ui->screen.y - title * 2.0f, 0.0f)));
	
	if (!window->is_collapsed) {
		const float room = ui->screen.y - window->box.top - title - UI_MARGIN * ui->scale;
		height = (window->height > 0.0f) ? window->height : (title + window->content_height + ui->padding * 2.0f);
		height = fmaxf(fminf(height, room), title * 2.0f);
	}
	
	window->box.right = window->box.left + roundf(window->width);
	window->box.bottom = window->box.top + roundf(height);
}

static void ui_drag_window(UI* const ui, ui_window* const window, const ui_box title)
{
	const uint32_t id = ui_id(ui, "#title");
	const ui_state state = ui_interact(ui, id, title);
	const bool on_arrow = ui->mouse.x < title.left + ui->line;
	
	if (state.is_pressed) {
		ui->grab = (ROSE_Vec2) { .x = ui->mouse.x - window->box.left, .y = ui->mouse.y - window->box.top };
	}
	
	if (state.is_held && !on_arrow) {
		const float width = ui_width(window->box), height = ui_height(window->box);
		window->box.left = roundf(ui->mouse.x - ui->grab.x);
		window->box.top = roundf(ui->mouse.y - ui->grab.y);
		window->box.right = window->box.left + width;
		window->box.bottom = window->box.top + height;
		window->is_right = window->box.left + width * 0.5f > ui->screen.x * 0.5f;
	}
	
	if (state.is_clicked) {
		const bool is_double = ui->click.id == id && ROSE_WindowTime() - ui->click.time < UI_DOUBLE_CLICK_TIME;
		window->is_collapsed = (on_arrow || is_double) ? !window->is_collapsed : window->is_collapsed;
		ui->click.id = is_double ? 0u : id;
		ui->click.time = ROSE_WindowTime();
	}
}

static void ui_find_hovered_window(UI* const ui)
{
	uint32_t i = 0;
	ui->hovered_window = UI_NONE;
	
	for (i = 0; i < ui->window_count; i++) {
		const ui_window* const window = &ui->windows[ui->order[i]];
		
		if (window->was_shown && ui_contains(window->box, ui->mouse)) {
			ui->hovered_window = ui->order[i];
		}
	}
}

static ui_box ui_place(UI* const ui, const float height)
{
	const float room = ui_width(ui->content) - ui->gap * (float)(ui->row.columns - 1u);
	const float step = room / (float)ui->row.columns + ui->gap;
	ui_box box = { .left = 0.0f };
	
	if (ui->row.column == 0) {
		ui->row.top = ui->cursor;
		ui->row.bottom = ui->cursor;
	}
	
	box.left = roundf(ui->content.left + step * (float)ui->row.column);
	box.right = roundf(ui->content.left + step * (float)(ui->row.column + 1u) - ui->gap);
	box.top = roundf(ui->row.top);
	box.bottom = roundf(ui->row.top + height);
	ui->row.bottom = fmaxf(ui->row.bottom, box.bottom);
	ui->row.column++;
	
	if (ui->row.column == ui->row.columns) {
		ui->cursor = ui->row.bottom + ui->gap;
		ui->row.column = 0;
		ui->row.columns = 1;
	}
	
	return box;
}

static bool ui_contains(const ui_box box, const ROSE_Vec2 point)
{
	return point.x >= box.left && point.y >= box.top && point.x < box.right && point.y < box.bottom;
}

static ui_box ui_overlap(const ui_box a, const ui_box b)
{
	return (ui_box) {
		.left = fmaxf(a.left, b.left),
		.top = fmaxf(a.top, b.top),
		.right = fminf(a.right, b.right),
		.bottom = fminf(a.bottom, b.bottom),
	};
}

static ui_box ui_inset(const ui_box box, const float amount)
{
	return (ui_box) { .left = box.left + amount, .top = box.top + amount, .right = box.right - amount, .bottom = box.bottom - amount };
}

static float ui_width(const ui_box box)
{
	return box.right - box.left;
}

static float ui_height(const ui_box box)
{
	return box.bottom - box.top;
}

static ui_state ui_interact(UI* const ui, const uint32_t id, const ui_box box)
{
	const bool is_inside = ui_contains(ui_overlap(box, ui->clip), ui->mouse);
	const bool is_free = ui->owner != UI_OWNER_BACKGROUND && (ui->active == 0 || ui->active == id);
	ui_state state = { .is_hovered = is_inside && is_free && ui->hovered_window == ui->current };
	
	if (state.is_hovered && ui->is_pressed) {
		ui->active = id;
		state.is_pressed = true;
	}
	
	if (state.is_hovered) {
		ui->hover.next = id;
	}
	
	state.is_held = ui->active == id;
	state.is_clicked = state.is_held && state.is_hovered && ui->is_released;
	ui->last.id = id;
	ui->last.is_hovered = state.is_hovered;
	return state;
}

static ROSE_Color ui_widget_color(const ui_state state)
{
	return state.is_held ? UI_COLOR_WIDGET_HELD : state.is_hovered ? UI_COLOR_WIDGET_HOVERED : UI_COLOR_WIDGET;
}

static void ui_push_quad(UI* const ui, const ui_box box, const ROSE_Vec2 from, const ROSE_Vec2 to, const ROSE_Color colors[4])
{
	static constexpr uint32_t corners[6] = { 0, 1, 2, 0, 2, 3 };
	const ui_box seen = ui_overlap(box, ui->clip);
	const float left = (seen.left - box.left) / ui_width(box), right = (seen.right - box.left) / ui_width(box);
	const float top = (seen.top - box.top) / ui_height(box), bottom = (seen.bottom - box.top) / ui_height(box);
	const float across[4] = { left, right, right, left };
	const float down[4] = { top, top, bottom, bottom };
	uint32_t i = 0;
	
	if (seen.left >= seen.right || seen.top >= seen.bottom) {
		return;
	}
	
	for (i = 0; i < 6u; i++) {
		const float u = across[corners[i]], v = down[corners[i]];
		const ROSE_Color upper = {
			.r = ROSE_Lerp(colors[0].r, colors[1].r, u),
			.g = ROSE_Lerp(colors[0].g, colors[1].g, u),
			.b = ROSE_Lerp(colors[0].b, colors[1].b, u),
			.a = ROSE_Lerp(colors[0].a, colors[1].a, u),
		};
		const ROSE_Color lower = {
			.r = ROSE_Lerp(colors[2].r, colors[3].r, u),
			.g = ROSE_Lerp(colors[2].g, colors[3].g, u),
			.b = ROSE_Lerp(colors[2].b, colors[3].b, u),
			.a = ROSE_Lerp(colors[2].a, colors[3].a, u),
		};
		ui->layer->array = (ROSE_Vertex2D*)ui_reserved(ui->layer->array, ui->layer->count, &ui->layer->capacity, sizeof(ROSE_Vertex2D));
		ui->layer->array[ui->layer->count] = (ROSE_Vertex2D) {
			.position = { .x = ROSE_Lerp(box.left, box.right, u), .y = ROSE_Lerp(box.top, box.bottom, v) },
			.texcoords = { .x = ROSE_Lerp(from.x, to.x, u), .y = ROSE_Lerp(from.y, to.y, v) },
			.color = {
				.r = ROSE_Lerp(upper.r, lower.r, v),
				.g = ROSE_Lerp(upper.g, lower.g, v),
				.b = ROSE_Lerp(upper.b, lower.b, v),
				.a = ROSE_Lerp(upper.a, lower.a, v),
			},
		};
		ui->layer->count++;
	}
}

static void ui_push_sloped_quad(UI* const ui, const ROSE_Vec2 positions[4], const ROSE_Color colors[4])
{
	static constexpr uint32_t corners[6] = { 0, 1, 2, 0, 2, 3 };
	const ROSE_Vec2 white = ATLAS_White(ui->atlas);
	uint32_t i = 0;
	
	for (i = 0; i < 6u; i++) {
		ui->layer->array = (ROSE_Vertex2D*)ui_reserved(ui->layer->array, ui->layer->count, &ui->layer->capacity, sizeof(ROSE_Vertex2D));
		ui->layer->array[ui->layer->count] = (ROSE_Vertex2D) {
			.position = positions[corners[i]],
			.texcoords = white,
			.color = colors[corners[i]],
		};
		ui->layer->count++;
	}
}

static void ui_draw_box(UI* const ui, const ui_box box, const ROSE_Color color)
{
	ui_draw_gradient(ui, box, color, color, color, color);
}

static void ui_draw_gradient(UI* const ui, const ui_box box, const ROSE_Color top_left, const ROSE_Color top_right,
	const ROSE_Color bottom_left, const ROSE_Color bottom_right)
{
	const ROSE_Color colors[4] = { top_left, top_right, bottom_left, bottom_right };
	ui_push_quad(ui, box, ATLAS_White(ui->atlas), ATLAS_White(ui->atlas), colors);
}

static void ui_draw_round_box(UI* const ui, const ui_box box, const ROSE_Color color)
{
	const ATLAS_Glyph* const corner = ATLAS_ImageGet(ui->atlas, UI_IMAGE_CORNER);
	const ROSE_Vec2 from = corner->texcoords_from, to = corner->texcoords_to, middle = ROSE_Vec2Lerp(from, to, 0.5f);
	const float radius = corner->size.x * 0.5f;
	const ROSE_Color colors[4] = { color, color, color, color };
	const ui_box inner = ui_inset(box, radius);
	
	if (ui_width(box) < radius * 2.0f || ui_height(box) < radius * 2.0f) {
		ui_draw_box(ui, box, color);
		return;
	}
	
	ui_push_quad(ui, (ui_box) { .left = box.left, .top = box.top, .right = inner.left, .bottom = inner.top }, from, middle, colors);
	ui_push_quad(ui, (ui_box) { .left = inner.right, .top = box.top, .right = box.right, .bottom = inner.top },
		(ROSE_Vec2) { .x = middle.x, .y = from.y }, (ROSE_Vec2) { .x = to.x, .y = middle.y }, colors);
	ui_push_quad(ui, (ui_box) { .left = box.left, .top = inner.bottom, .right = inner.left, .bottom = box.bottom },
		(ROSE_Vec2) { .x = from.x, .y = middle.y }, (ROSE_Vec2) { .x = middle.x, .y = to.y }, colors);
	ui_push_quad(ui, (ui_box) { .left = inner.right, .top = inner.bottom, .right = box.right, .bottom = box.bottom }, middle, to, colors);
	ui_draw_box(ui, (ui_box) { .left = inner.left, .top = box.top, .right = inner.right, .bottom = inner.top }, color);
	ui_draw_box(ui, (ui_box) { .left = box.left, .top = inner.top, .right = box.right, .bottom = inner.bottom }, color);
	ui_draw_box(ui, (ui_box) { .left = inner.left, .top = inner.bottom, .right = inner.right, .bottom = box.bottom }, color);
}

static void ui_draw_image(UI* const ui, const ui_image image, const ROSE_Vec2 center, const ROSE_Color color)
{
	const ATLAS_Glyph* const glyph = ATLAS_ImageGet(ui->atlas, (uint32_t)image);
	const float left = roundf(center.x - glyph->size.x * 0.5f), top = roundf(center.y - glyph->size.y * 0.5f);
	const ui_box box = { .left = left, .top = top, .right = left + glyph->size.x, .bottom = top + glyph->size.y };
	const ROSE_Color colors[4] = { color, color, color, color };
	ui_push_quad(ui, box, glyph->texcoords_from, glyph->texcoords_to, colors);
}

static float ui_draw_text(UI* const ui, const ROSE_Vec2 baseline, const char* const text, const size_t size, const ROSE_Color color)
{
	const ROSE_Color colors[4] = { color, color, color, color };
	uint32_t previous = 0;
	float pen = baseline.x;
	size_t at = 0;
	
	while (at < size) {
		const uint32_t codepoint = ATLAS_NextCodepoint(text, size, &at);
		const ATLAS_Glyph* const glyph = ATLAS_GlyphGet(ui->atlas, codepoint);
		ui_box box = { .left = 0.0f };
		pen += ATLAS_Kerning(ui->atlas, previous, codepoint);
		box.left = roundf(pen) + glyph->offset.x;
		box.top = baseline.y + glyph->offset.y;
		box.right = box.left + glyph->size.x;
		box.bottom = box.top + glyph->size.y;
		
		if (glyph->size.x > 0.0f) {
			ui_push_quad(ui, box, glyph->texcoords_from, glyph->texcoords_to, colors);
		}
		
		pen += glyph->advance;
		previous = codepoint;
	}
	
	return pen;
}

static void ui_draw_label(UI* const ui, const ui_box box, const char* const text, const ROSE_Color color, const float align)
{
	static constexpr char dots[] = "...";
	const size_t size = strlen(text);
	const float width = ATLAS_TextWidth(ui->atlas, text, size);
	const float dots_width = ATLAS_TextWidth(ui->atlas, dots, sizeof(dots) - 1u);
	ROSE_Vec2 baseline = {
		.x = roundf(box.left + fmaxf(ui_width(box) - width, 0.0f) * align),
		.y = roundf((box.top + box.bottom + ATLAS_CapitalHeight(ui->atlas)) * 0.5f),
	};
	
	if (width <= ui_width(box) + 1.0f) {
		(void)ui_draw_text(ui, baseline, text, size, color);
		return;
	}
	
	baseline.x = ui_draw_text(ui, baseline, text, ui_fitting(ui, text, size, ui_width(box) - dots_width), color);
	(void)ui_draw_text(ui, baseline, dots, sizeof(dots) - 1u, color);
}

static float ui_draw_wrapped(UI* const ui, const ui_box box, const char* const text, const ROSE_Color color, const bool is_drawn)
{
	const float line = roundf(ui->line * 0.8f);
	size_t start = 0;
	float height = 0.0f;
	
	while (text[start] != '\0') {
		const size_t length = strcspn(&text[start], "\n");
		size_t fitting = ui_fitting(ui, &text[start], length, ui_width(box) + 1.0f);
		size_t end = fitting;
		
		while (fitting < length && end > 0 && text[start + end] != ' ') {
			end--;
		}
		
		fitting = (end > 0) ? end : (fitting > 0) ? fitting : 1u;
		fitting = (length == 0) ? 0u : fitting;
		
		if (is_drawn) {
			const float baseline = roundf(box.top + height + (line + ATLAS_CapitalHeight(ui->atlas)) * 0.5f);
			(void)ui_draw_text(ui, (ROSE_Vec2) { .x = box.left, .y = baseline }, &text[start], fitting, color);
		}
		
		height += line;
		start += fitting;
		start += (text[start] == ' ' || text[start] == '\n') ? 1u : 0u;
	}
	
	return height;
}

static size_t ui_fitting(const UI* const ui, const char* const text, const size_t size, const float width)
{
	uint32_t previous = 0;
	float pen = 0.0f;
	size_t at = 0;
	
	while (at < size) {
		const size_t before = at;
		const uint32_t codepoint = ATLAS_NextCodepoint(text, size, &at);
		pen += ATLAS_Kerning(ui->atlas, previous, codepoint) + ATLAS_GlyphGet(ui->atlas, codepoint)->advance;
		previous = codepoint;
		
		if (pen > width) {
			return before;
		}
	}
	
	return size;
}

static float ui_scroll_bar(UI* const ui, const uint32_t id, const ui_box box, const float scroll, const float visible, const float total)
{
	const float limit = fmaxf(total - visible, 0.0f);
	const float length = fmaxf(ui_height(box) * visible / fmaxf(total, 1.0f), ui->line);
	const float travel = ui_height(box) - length;
	float value = ROSE_Clamp(scroll, 0.0f, limit);
	ui_state state = { .is_hovered = false };
	ui_box handle = box;
	
	if (limit <= 0.0f || travel <= 0.0f) {
		return 0.0f;
	}
	
	state = ui_interact(ui, id, box);
	
	if (state.is_pressed) {
		const float top = box.top + travel * value / limit;
		const bool on_handle = ui->mouse.y >= top && ui->mouse.y < top + length;
		ui->grab.y = on_handle ? (ui->mouse.y - top) : (length * 0.5f);
	}
	
	if (state.is_held) {
		value = ROSE_Clamp((ui->mouse.y - ui->grab.y - box.top) / travel, 0.0f, 1.0f) * limit;
	}
	
	handle.top = roundf(box.top + travel * value / limit);
	handle.bottom = handle.top + roundf(length);
	ui_draw_round_box(ui, ui_inset(handle, 1.0f), ui_widget_color(state));
	return value;
}

static void ui_show_text(UI* const ui, const ROSE_Color color, const char* const format, va_list arguments)
{
	const float width = (ui_width(ui->content) - ui->gap * (float)(ui->row.columns - 1u)) / (float)ui->row.columns;
	char text[UI_TEXT_SIZE] = { 0 };
	float height = 0.0f;
	vsnprintf(text, sizeof(text), format, arguments);
	height = ui_draw_wrapped(ui, (ui_box) { .left = 0.0f, .right = width }, text, color, false);
	(void)ui_draw_wrapped(ui, ui_place(ui, fmaxf(height, ui->line)), text, color, true);
}

static size_t ui_next(const char* const text, const size_t at)
{
	size_t next = at;
	
	if (text[next] != '\0') {
		next++;
	}
	
	while (((uint8_t)text[next] & 0xC0u) == 0x80u) {
		next++;
	}
	
	return next;
}

static size_t ui_previous(const char* const text, const size_t at)
{
	size_t previous = (at > 0) ? (at - 1u) : 0u;
	
	while (previous > 0 && ((uint8_t)text[previous] & 0xC0u) == 0x80u) {
		previous--;
	}
	
	return previous;
}

static size_t ui_text_position(const UI* const ui, const char* const text, const float x)
{
	size_t at = 0;
	
	while (text[at] != '\0') {
		const size_t next = ui_next(text, at);
		const float middle = (ATLAS_TextWidth(ui->atlas, text, at) + ATLAS_TextWidth(ui->atlas, text, next)) * 0.5f;
		
		if (x < middle) {
			return at;
		}
		
		at = next;
	}
	
	return at;
}

static void ui_edit_text(UI* const ui, char* const buffer, const size_t size)
{
	uint32_t i = 0;
	ui->text.caret = (ui->text.caret > strlen(buffer)) ? strlen(buffer) : ui->text.caret;
	ui->text.anchor = (ui->text.anchor > strlen(buffer)) ? strlen(buffer) : ui->text.anchor;
	
	for (i = 0; i < ui->typed.count && ui->focused != 0; i++) {
		const ui_typed* const typed = &ui->typed.array[i];
		const bool has_selection = ui->text.caret != ui->text.anchor;
		bool is_move = false;
		ui->text.since = ROSE_WindowTime();
		
		if (typed->text[0] != '\0') {
			ui_insert_text(ui, buffer, size, typed->text);
		}
		
		switch (typed->key) {
			case (SDLK_BACKSPACE): {
				ui->text.anchor = has_selection ? ui->text.anchor : ui_previous(buffer, ui->text.caret);
				ui_delete_selection(ui, buffer);
			} break;
			
			case (SDLK_DELETE): {
				ui->text.anchor = has_selection ? ui->text.anchor : ui_next(buffer, ui->text.caret);
				ui_delete_selection(ui, buffer);
			} break;
			
			case (SDLK_LEFT): {
				ui->text.caret = ui_previous(buffer, ui->text.caret);
				is_move = true;
			} break;
			
			case (SDLK_RIGHT): {
				ui->text.caret = ui_next(buffer, ui->text.caret);
				is_move = true;
			} break;
			
			case (SDLK_HOME): {
				ui->text.caret = 0;
				is_move = true;
			} break;
			
			case (SDLK_END): {
				ui->text.caret = strlen(buffer);
				is_move = true;
			} break;
			
			case (SDLK_A): {
				if (typed->is_control) {
					ui->text.anchor = 0;
					ui->text.caret = strlen(buffer);
				}
			} break;
			
			case (SDLK_C):
			case (SDLK_X): {
				if (typed->is_control && has_selection) {
					const size_t from = (ui->text.caret < ui->text.anchor) ? ui->text.caret : ui->text.anchor;
					const size_t to = (ui->text.caret < ui->text.anchor) ? ui->text.anchor : ui->text.caret;
					char copied[UI_TEXT_SIZE] = { 0 };
					snprintf(copied, sizeof(copied), "%.*s", (int)(to - from), &buffer[from]);
					SDL_SetClipboardText(copied);
					
					if (typed->key == SDLK_X) {
						ui_delete_selection(ui, buffer);
					}
				}
			} break;
			
			case (SDLK_V): {
				if (typed->is_control) {
					char* const pasted = SDL_GetClipboardText();
					
					if (pasted != nullptr) {
						pasted[strcspn(pasted, "\r\n\t")] = '\0';
						ui_insert_text(ui, buffer, size, pasted);
						SDL_free(pasted);
					}
				}
			} break;
			
			case (SDLK_ESCAPE): {
				snprintf(buffer, size, "%s", ui->text.original);
				ui->unfocused = ui->focused;
				ui->focused = 0;
				ui->text.is_changed = true;
			} break;
			
			case (SDLK_RETURN):
			case (SDLK_KP_ENTER):
			case (SDLK_TAB): {
				ui->unfocused = ui->focused;
				ui->focused = 0;
			} break;
			
			default: break;
		}
		
		if (is_move && !typed->is_shift) {
			ui->text.anchor = ui->text.caret;
		}
	}
}

static void ui_insert_text(UI* const ui, char* const buffer, const size_t size, const char* const text)
{
	const size_t length = strlen(text);
	size_t used = 0;
	ui_delete_selection(ui, buffer);
	used = strlen(buffer);
	
	if (used + length + 1u > size) {
		return;
	}
	
	memmove(&buffer[ui->text.caret + length], &buffer[ui->text.caret], used - ui->text.caret + 1u);
	memcpy(&buffer[ui->text.caret], text, length);
	ui->text.caret += length;
	ui->text.anchor = ui->text.caret;
	ui->text.is_changed = true;
}

static void ui_delete_selection(UI* const ui, char* const buffer)
{
	const size_t from = (ui->text.caret < ui->text.anchor) ? ui->text.caret : ui->text.anchor;
	const size_t to = (ui->text.caret < ui->text.anchor) ? ui->text.anchor : ui->text.caret;
	
	if (from != to) {
		memmove(&buffer[from], &buffer[to], strlen(&buffer[to]) + 1u);
		ui->text.caret = from;
		ui->text.anchor = from;
		ui->text.is_changed = true;
	}
}

static ui_hsv ui_hsv_from(const ROSE_Color color, const ui_hsv fallback)
{
	const float highest = fmaxf(fmaxf(color.r, color.g), color.b), lowest = fminf(fminf(color.r, color.g), color.b);
	const float range = highest - lowest;
	ui_hsv hsv = { .hue = fallback.hue, .saturation = (highest > 0.0f) ? (range / highest) : fallback.saturation, .value = highest };
	
	if (range <= 0.0f) {
		return hsv;
	}
	
	if (highest == color.r) {
		hsv.hue = (color.g - color.b) / range / 6.0f;
	}
	
	else if (highest == color.g) {
		hsv.hue = ((color.b - color.r) / range + 2.0f) / 6.0f;
	}
	
	else {
		hsv.hue = ((color.r - color.g) / range + 4.0f) / 6.0f;
	}
	
	hsv.hue = (hsv.hue < 0.0f) ? (hsv.hue + 1.0f) : hsv.hue;
	return hsv;
}

static ROSE_Color ui_hsv_color(const ui_hsv hsv)
{
	const float chroma = hsv.value * hsv.saturation, base = hsv.value - chroma;
	const float red = ROSE_Clamp(fabsf(hsv.hue * 6.0f - 3.0f) - 1.0f, 0.0f, 1.0f);
	const float green = ROSE_Clamp(2.0f - fabsf(hsv.hue * 6.0f - 2.0f), 0.0f, 1.0f);
	const float blue = ROSE_Clamp(2.0f - fabsf(hsv.hue * 6.0f - 4.0f), 0.0f, 1.0f);
	return ROSE_COLOR_RGBA(
		roundf((base + chroma * red) * 255.0f),
		roundf((base + chroma * green) * 255.0f),
		roundf((base + chroma * blue) * 255.0f),
		255
	);
}

static ROSE_Color ui_faded(const ROSE_Color color, const float alpha)
{
	return (ROSE_Color) { .r = color.r, .g = color.g, .b = color.b, .a = color.a * alpha };
}

static bool ui_same_color(const ROSE_Color a, const ROSE_Color b)
{
	return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}

