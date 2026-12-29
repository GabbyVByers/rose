
/*
 *   Source [gui.c]
 */

#include "gui.h"
#include "atlas.h"
#include "input.h"
#include "memory.h"
#include <SDL3/SDL.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

constexpr static float GUI_WIDTH = 340.0f;
constexpr static float GUI_LINE = 18.0f;
constexpr static float GUI_GAP = 2.0f;
constexpr static float GUI_PADDING = 8.0f;
constexpr static float GUI_FONT_SIZE = 13.0f;
constexpr static float GUI_SCROLL_ROWS = 3.0f;
constexpr static size_t GUI_TEXT_SIZE = 256u;
constexpr static size_t GUI_HEX_SIZE = 7u;

constexpr static MATHS_Color GUI_COLOR_WINDOW = { .r = 0.06f, .g = 0.06f, .b = 0.06f, .a = 1.0f };
constexpr static MATHS_Color GUI_COLOR_TITLE = { .r = 0.16f, .g = 0.29f, .b = 0.48f, .a = 1.0f };
constexpr static MATHS_Color GUI_COLOR_WIDGET = { .r = 0.11f, .g = 0.18f, .b = 0.29f, .a = 1.0f };
constexpr static MATHS_Color GUI_COLOR_HOVERED = { .r = 0.14f, .g = 0.27f, .b = 0.43f, .a = 1.0f };
constexpr static MATHS_Color GUI_COLOR_CHOSEN = { .r = 0.19f, .g = 0.42f, .b = 0.68f, .a = 1.0f };
constexpr static MATHS_Color GUI_COLOR_TEXT = { .r = 1.0f, .g = 1.0f, .b = 1.0f, .a = 1.0f };
constexpr static MATHS_Color GUI_COLOR_TEXT_FAINT = { .r = 0.5f, .g = 0.5f, .b = 0.5f, .a = 1.0f };

typedef struct {
	float left;
	float top;
	float right;
	float bottom;
} gui_box;

struct GUI {
	GPU* gpu;
	ATLAS* atlas;
	GPU_Buffer* buffer;
	struct { GPU_Vertex* array; uint32_t count; uint32_t capacity; } vertices;
	float scale;
	float line;
	float gap;
	float padding;
	gui_box window;
	uint32_t window_vertex;
	bool is_closed;
	gui_box box;
	float cursor;
	uint32_t columns;
	uint32_t column;
	MATHS_Color swatch;
	bool is_pressed;
	bool is_over;
	bool had_mouse;
	bool was_down;
	const void* held;
	const void* focused;
	char hex[GUI_HEX_SIZE];
};

static bool gui_contains(const GUI*, gui_box);
static bool gui_place(GUI*);
static bool gui_shortcut(const GUI*, const char*);
static void gui_fill(GUI*, gui_box, MATHS_Color);
static void gui_push(GUI*, gui_box, MATHS_Vec2, MATHS_Vec2, MATHS_Color);
static void gui_write(GUI*, const char*, MATHS_Color);
static void gui_write_part(GUI*, float, const char*, size_t, MATHS_Color);
static float gui_slide(GUI*, const void*, const char*, float, float, float, float);
static void gui_input(GUI*, const void*, const char*, char*, size_t);
static void gui_erase(char*, bool);

/*
 *   API
 */

GUI* GUI_Create(GPU* const gpu, SDL_Window* const window, const char* const font)
{
	GUI* const gui = MEMORY_CREATE(GUI, 1);
	gui->gpu = gpu;
	gui->scale = MATHS_Clamp(SDL_GetWindowDisplayScale(window), 1.0f, 3.0f);
	gui->atlas = ATLAS_Create(gpu, (ATLAS_Options) { .font = font, .size = roundf(GUI_FONT_SIZE * gui->scale) });
	gui->buffer = GPU_BufferCreate(gpu, sizeof(GPU_Vertex));
	gui->line = roundf(GUI_LINE * gui->scale);
	gui->gap = roundf(GUI_GAP * gui->scale);
	gui->padding = roundf(GUI_PADDING * gui->scale);
	SDL_StartTextInput(window);
	return gui;
}

void GUI_Destroy(GUI* const gui)
{
	if (gui == nullptr) {
		return;
	}
	
	ATLAS_Destroy(gui->atlas);
	GPU_BufferDestroy(gui->buffer);
	free(gui->vertices.array);
	free(gui);
}

void GUI_Begin(GUI* const gui)
{
	gui->is_pressed = (input.buttons_pressed & SDL_BUTTON_LMASK) != 0;
	gui->held = ((input.buttons_held & SDL_BUTTON_LMASK) != 0) ? gui->held : nullptr;
	gui->focused = gui->is_pressed ? nullptr : gui->focused;
	gui->is_over = false;
	gui->vertices.count = 0;
}

void GUI_Draw(GUI* const gui)
{
	gui->had_mouse = GUI_HasMouse(gui);
	gui->was_down = input.buttons_held != 0;
	GPU_BufferUpdate(gui->buffer, gui->vertices.array, gui->vertices.count);
	GPU_TrianglesDraw(gui->buffer, (GPU_DrawOptions) {
		.texture = ATLAS_Texture(gui->atlas),
		.camera = GPU_FlatCamera(gui->gpu, (MATHS_Vec2) { .x = 0.0f }, 1.0f),
	});
}

bool GUI_HasMouse(const GUI* const gui)
{
	return gui->was_down ? gui->had_mouse : gui->is_over;
}

bool GUI_HasKeyboard(const GUI* const gui)
{
	return gui->focused != nullptr;
}

void GUI_WindowBegin(GUI* const gui, const char* const title, bool* const is_open, const float across)
{
	const float width = roundf(GUI_WIDTH * gui->scale);
	
	if (gui_shortcut(gui, title)) {
		*is_open = !*is_open;
		gui->focused = nullptr;
	}
	
	gui->is_closed = !*is_open;
	gui->window.left = roundf((GPU_FrameSize(gui->gpu).x - width) * across);
	gui->window.right = gui->window.left + width;
	gui->window_vertex = gui->vertices.count;
	gui_fill(gui, gui->window, GUI_COLOR_WINDOW);
	gui->cursor = 0.0f;
	GUI_Columns(gui, 1);
	(void)gui_place(gui);
	gui_fill(gui, (gui_box) { .left = gui->window.left, .top = gui->box.top, .right = gui->window.right, .bottom = gui->box.bottom }, GUI_COLOR_TITLE);
	gui_write(gui, title, GUI_COLOR_TEXT);
}

void GUI_WindowEnd(GUI* const gui)
{
	const uint32_t count = gui->vertices.count;
	gui->window.bottom = gui->cursor;
	gui->vertices.count = gui->window_vertex;
	gui_fill(gui, gui->window, GUI_COLOR_WINDOW);
	gui->vertices.count = count;
	gui->is_over = gui->is_over || gui_contains(gui, gui->window);
}

void GUI_ScreenBegin(GUI* const gui, const char* const title)
{
	gui->is_closed = false;
	gui->window = (gui_box) { .right = roundf(GUI_WIDTH * gui->scale) };
	gui->cursor = 0.0f;
	GUI_Columns(gui, 1);
	(void)gui_place(gui);
	gui_fill(gui, (gui_box) { .right = GPU_FrameSize(gui->gpu).x, .bottom = gui->box.bottom }, GUI_COLOR_TITLE);
	gui_write(gui, title, GUI_COLOR_TEXT);
}

uint32_t GUI_Menu(GUI* const gui, const char* const* const labels, const uint32_t count)
{
	const MATHS_Vec2 frame = GPU_FrameSize(gui->gpu);
	float width = 0.0f;
	uint32_t pressed = count, i = 0;
	
	for (i = 0; i < count; i++) {
		width = fmaxf(width, ATLAS_TextWidth(gui->atlas, labels[i], strlen(labels[i])) + gui->gap * 4.0f + gui->padding * 2.0f);
	}
	
	gui->is_closed = false;
	gui->window.left = roundf((frame.x - width) * 0.5f);
	gui->window.right = gui->window.left + width;
	gui->cursor = roundf((frame.y - (gui->line + gui->gap) * (float)count) * 0.5f);
	GUI_Columns(gui, 1);
	
	for (i = 0; i < count; i++) {
		pressed = GUI_Button(gui, labels[i]) ? i : pressed;
	}
	
	return pressed;
}

void GUI_Columns(GUI* const gui, const uint32_t count)
{
	gui->columns = count;
	gui->column = 0;
}

void GUI_Title(GUI* const gui, const char* const title)
{
	GUI_Columns(gui, 1);
	gui->cursor += gui->padding;
	(void)gui_place(gui);
	gui_write(gui, title, GUI_COLOR_TEXT_FAINT);
}

bool GUI_Fold(GUI* const gui, const char* const title, bool* const is_open)
{
	char text[GUI_TEXT_SIZE] = { 0 };
	GUI_Columns(gui, 1);
	snprintf(text, sizeof(text), "%s %s", *is_open ? "-" : "+", title);
	*is_open = GUI_Button(gui, text) ? !*is_open : *is_open;
	return *is_open;
}

void GUI_Text(GUI* const gui, const char* const format, ...)
{
	char text[GUI_TEXT_SIZE] = { 0 };
	va_list arguments = { 0 };
	va_start(arguments, format);
	vsnprintf(text, sizeof(text), format, arguments);
	va_end(arguments);
	(void)gui_place(gui);
	gui_write(gui, text, GUI_COLOR_TEXT);
}

void GUI_Paragraph(GUI* const gui, const uint32_t rows, const char* const text)
{
	const char* rest = text;
	uint32_t i = 0;
	
	for (i = 0; i < rows; i++) {
		size_t size = 0, longer = strcspn(rest, " ");
		(void)gui_place(gui);
		
		do {
			size = longer;
			longer += (rest[size] == ' ') ? (1u + strcspn(&rest[size + 1u], " ")) : 0u;
		} while (longer > size && ATLAS_TextWidth(gui->atlas, rest, longer) <= gui->box.right - gui->box.left - gui->gap * 4.0f);
		
		gui_write_part(gui, gui->box.left + gui->gap * 2.0f, rest, size, GUI_COLOR_TEXT_FAINT);
		rest += size + ((rest[size] == ' ') ? 1u : 0u);
	}
}

bool GUI_Button(GUI* const gui, const char* const label)
{
	const bool is_hovered = gui_place(gui);
	gui_fill(gui, gui->box, is_hovered ? GUI_COLOR_HOVERED : GUI_COLOR_WIDGET);
	gui_write(gui, label, GUI_COLOR_TEXT);
	return (is_hovered && gui->is_pressed) || gui_shortcut(gui, label);
}

void GUI_Checkbox(GUI* const gui, const char* const label, bool* const value)
{
	const bool is_hovered = gui_place(gui);
	const float size = gui->line, inset = gui->gap * 2.0f;
	const gui_box box = { .left = gui->box.left, .top = gui->box.top, .right = gui->box.left + size, .bottom = gui->box.bottom };
	const gui_box mark = { .left = box.left + inset, .top = box.top + inset, .right = box.right - inset, .bottom = box.bottom - inset };
	*value = ((is_hovered && gui->is_pressed) || gui_shortcut(gui, label)) ? !*value : *value;
	gui_fill(gui, box, is_hovered ? GUI_COLOR_HOVERED : GUI_COLOR_WIDGET);
	gui_fill(gui, mark, *value ? GUI_COLOR_CHOSEN : GUI_COLOR_WINDOW);
	gui->box.left += size;
	gui_write(gui, label, GUI_COLOR_TEXT);
}

void GUI_Choice(GUI* const gui, const char* const label, uint32_t* const value, const uint32_t choice)
{
	const bool is_hovered = gui_place(gui);
	*value = ((is_hovered && gui->is_pressed) || gui_shortcut(gui, label)) ? choice : *value;
	gui_fill(gui, gui->box, (*value == choice) ? GUI_COLOR_CHOSEN : is_hovered ? GUI_COLOR_HOVERED : GUI_COLOR_WIDGET);
	gui_write(gui, label, GUI_COLOR_TEXT);
}

void GUI_Slider(GUI* const gui, const char* const label, float* const value, const float minimum, const float maximum, const float step)
{
	*value = gui_slide(gui, value, label, *value, minimum, maximum, step);
}

void GUI_Input(GUI* const gui, const char* const label, char* const text, const size_t size)
{
	gui_input(gui, text, label, text, size);
}

void GUI_Focus(GUI* const gui, const char* const text)
{
	gui->focused = text;
}

void GUI_Color(GUI* const gui, const char* const label, MATHS_Color* const color)
{
	const bool was_focused = gui->focused == color;
	const uint32_t pixel = MATHS_ColorPixel(*color);
	unsigned red = 0, green = 0, blue = 0;
	char hex[GUI_HEX_SIZE] = { 0 };
	snprintf(hex, sizeof(hex), "%02X%02X%02X", pixel & 0xFFu, pixel >> 8 & 0xFFu, pixel >> 16 & 0xFFu);
	GUI_Columns(gui, 1);
	GUI_Swatch(gui, *color);
	gui_input(gui, color, label, was_focused ? gui->hex : hex, GUI_HEX_SIZE);
	
	if (gui->focused == color && !was_focused) {
		gui->hex[0] = '\0';
	}
	
	if (was_focused && strlen(gui->hex) == GUI_HEX_SIZE - 1u && sscanf(gui->hex, "%2x%2x%2x", &red, &green, &blue) == 3) {
		*color = MATHS_COLOR_RGBA(red, green, blue, 255);
	}
	
	GUI_Columns(gui, 3);
	color->r = gui_slide(gui, &color->r, "Red", roundf(color->r * 255.0f), 0.0f, 255.0f, 1.0f) / 255.0f;
	color->g = gui_slide(gui, &color->g, "Green", roundf(color->g * 255.0f), 0.0f, 255.0f, 1.0f) / 255.0f;
	color->b = gui_slide(gui, &color->b, "Blue", roundf(color->b * 255.0f), 0.0f, 255.0f, 1.0f) / 255.0f;
	GUI_Columns(gui, 1);
}

void GUI_Swatch(GUI* const gui, const MATHS_Color color)
{
	gui->swatch = color;
}

void GUI_List(GUI* const gui, GUI_Rows* const rows, const uint32_t count, const uint32_t height)
{
	const float row = gui->line + gui->gap;
	const float room = floorf((GPU_FrameSize(gui->gpu).y - gui->cursor) / row);
	const float visible = fmaxf((height > 0) ? fminf(room, (float)height) : room, 1.0f);
	const float limit = fmaxf((float)count - visible, 0.0f);
	const gui_box box = { .left = gui->window.left, .top = gui->cursor, .right = gui->window.right, .bottom = gui->cursor + visible * row - gui->gap };
	const float part = (box.bottom - box.top) / fmaxf((float)count, 1.0f);
	gui_box bar = { .left = box.right - gui->padding + gui->gap, .top = box.top, .right = box.right, .bottom = box.bottom };
	float first = (float)rows->first;
	
	if (gui_contains(gui, box)) {
		first -= input.wheel * GUI_SCROLL_ROWS;
	}
	
	if (gui_contains(gui, bar) && gui->is_pressed) {
		gui->held = rows;
	}
	
	if (gui->held == rows) {
		first = roundf((input.mouse.y - box.top) / part - visible * 0.5f);
	}
	
	rows->first = (uint32_t)MATHS_Clamp(first, 0.0f, limit);
	rows->last = (uint32_t)fminf((float)rows->first + visible, (float)count);
	
	if (limit > 0.0f) {
		bar.top = box.top + part * (float)rows->first;
		bar.bottom = box.top + part * (float)rows->last;
		gui_fill(gui, bar, (gui->held == rows) ? GUI_COLOR_CHOSEN : GUI_COLOR_HOVERED);
	}
}

bool GUI_IsHovered(const GUI* const gui)
{
	return gui_contains(gui, gui->box);
}

/*
 *   Internal
 */

static bool gui_contains(const GUI* const gui, const gui_box box)
{
	const MATHS_Vec2 mouse = input.mouse;
	return !gui->is_closed && mouse.x >= box.left && mouse.y >= box.top && mouse.x < box.right && mouse.y < box.bottom;
}

static bool gui_place(GUI* const gui)
{
	const float left = gui->window.left + gui->padding, right = gui->window.right - gui->padding;
	const float step = (right - left + gui->gap) / (float)gui->columns;
	
	if (gui->column == 0) {
		gui->box.top = gui->cursor;
		gui->box.bottom = gui->cursor + gui->line;
		gui->cursor = gui->box.bottom + gui->gap;
	}
	
	gui->box.left = roundf(left + step * (float)gui->column);
	gui->box.right = roundf(left + step * (float)(gui->column + 1u)) - gui->gap;
	gui->column = (gui->column + 1u) % gui->columns;
	
	if (gui->swatch.a > 0.0f) {
		gui_fill(gui, (gui_box) { .left = gui->box.left, .top = gui->box.top, .right = gui->box.left + gui->line, .bottom = gui->box.bottom }, gui->swatch);
		gui->box.left += gui->line;
		gui->swatch.a = 0.0f;
	}
	
	return gui_contains(gui, gui->box);
}

static bool gui_shortcut(const GUI* const gui, const char* const label)
{
	const char* const shortcut = strrchr(label, '[');
	const INPUT_Typed* const typed = input.typed.array;
	uint32_t i = 0;
	
	for (i = 0; i < input.typed.count && shortcut != nullptr; i++) {
		char keys[GUI_TEXT_SIZE] = { 0 };
		const int size = snprintf(keys, sizeof(keys), "[%s%s%s]", typed[i].is_control ? "Ctrl+" : "", typed[i].is_shift ? "Shift+" : "",
			SDL_GetKeyName(typed[i].key));
		
		if (strcmp(shortcut, keys) == 0 && (size > 3 || gui->focused == nullptr)) {
			return true;
		}
	}
	
	return false;
}

static void gui_fill(GUI* const gui, const gui_box box, const MATHS_Color color)
{
	const MATHS_Vec2 white = ATLAS_White(gui->atlas);
	gui_push(gui, box, white, white, color);
}

static void gui_push(GUI* const gui, const gui_box box, const MATHS_Vec2 from, const MATHS_Vec2 to, const MATHS_Color color)
{
	uint32_t i = 0;
	
	for (i = 0; i < GPU_QUAD_SIZE && !gui->is_closed; i++) {
		const MATHS_Vec2 corner = GPU_QUAD[i];
		MEMORY_PUSH(&gui->vertices, (GPU_Vertex) {
			.position = { .x = MATHS_Lerp(box.left, box.right, corner.x), .y = MATHS_Lerp(box.top, box.bottom, corner.y) },
			.texcoords = { .x = MATHS_Lerp(from.x, to.x, corner.x), .y = MATHS_Lerp(from.y, to.y, corner.y) },
			.color = color,
		});
	}
}

static void gui_write(GUI* const gui, const char* const text, const MATHS_Color color)
{
	const size_t size = strcspn(text, "\t");
	const char* const detail = &text[size + ((text[size] == '\t') ? 1u : 0u)];
	const float left = gui->box.left + gui->gap * 2.0f, middle = left + ATLAS_TextWidth(gui->atlas, text, size) + gui->gap * 2.0f;
	const float right = gui->box.right - gui->gap * 2.0f - ATLAS_TextWidth(gui->atlas, detail, strlen(detail));
	gui_write_part(gui, left, text, size, color);
	gui_write_part(gui, fmaxf(middle, right), detail, strlen(detail), color);
}

static void gui_write_part(GUI* const gui, const float left, const char* const text, const size_t size, const MATHS_Color color)
{
	const float baseline = roundf((gui->box.top + gui->box.bottom + ATLAS_CapitalHeight(gui->atlas)) * 0.5f);
	float pen = left;
	uint32_t previous = 0;
	size_t at = 0;
	
	while (at < size) {
		const uint32_t codepoint = ATLAS_NextCodepoint(text, size, &at);
		const ATLAS_Glyph* const glyph = ATLAS_GlyphGet(gui->atlas, codepoint);
		gui_box box = { .top = baseline + glyph->offset.y, .bottom = baseline + glyph->offset.y + glyph->size.y };
		pen += ATLAS_Kerning(gui->atlas, previous, codepoint);
		box.left = roundf(pen) + glyph->offset.x;
		box.right = box.left + glyph->size.x;
		
		if (box.right > gui->box.right) {
			return;
		}
		
		gui_push(gui, box, glyph->texcoords_from, glyph->texcoords_to, color);
		pen += glyph->advance;
		previous = codepoint;
	}
}

static float gui_slide(GUI* const gui, const void* const id, const char* const label, const float value,
	const float minimum, const float maximum, const float step)
{
	const bool is_hovered = gui_place(gui);
	const gui_box box = gui->box;
	const float wheel = is_hovered ? input.wheel : 0.0f;
	gui_box filled = box;
	float result = value;
	char text[GUI_TEXT_SIZE] = { 0 };
	
	if (is_hovered && gui->is_pressed) {
		gui->held = id;
	}
	
	if (gui->held == id) {
		result = MATHS_Lerp(minimum, maximum, (input.mouse.x - box.left) / (box.right - box.left));
	}
	
	if (gui->held == id || wheel != 0.0f) {
		result = roundf(result / step + wheel) * step;
	}
	
	result = MATHS_Clamp(result, minimum, maximum);
	filled.right = roundf(MATHS_Lerp(box.left, box.right, (result - minimum) / (maximum - minimum)));
	snprintf(text, sizeof(text), "%s\t%g", label, (double)result);
	gui_fill(gui, box, is_hovered ? GUI_COLOR_HOVERED : GUI_COLOR_WIDGET);
	gui_fill(gui, filled, GUI_COLOR_CHOSEN);
	gui_write(gui, text, GUI_COLOR_TEXT);
	return result;
}

static void gui_input(GUI* const gui, const void* const id, const char* const label, char* const text, const size_t size)
{
	const bool is_hovered = gui_place(gui);
	const INPUT_Typed* const typed = input.typed.array;
	uint32_t i = 0;
	char shown[GUI_TEXT_SIZE] = { 0 };
	
	for (i = 0; i < input.typed.count && gui->focused == id; i++) {
		if (strlen(text) + strlen(typed[i].text) < size) {
			strcat(text, typed[i].text);
		}
		
		if (typed[i].key == SDLK_BACKSPACE) {
			gui_erase(text, typed[i].is_control);
		}
		
		if (typed[i].key == SDLK_RETURN || typed[i].key == SDLK_KP_ENTER || typed[i].key == SDLK_ESCAPE) {
			gui->focused = nullptr;
		}
	}
	
	if (is_hovered && gui->is_pressed) {
		gui->focused = id;
	}
	
	snprintf(shown, sizeof(shown), "%s\t%s%s", label, text, (gui->focused == id) ? "_" : "");
	gui_fill(gui, gui->box, (gui->focused == id) ? GUI_COLOR_TITLE : is_hovered ? GUI_COLOR_HOVERED : GUI_COLOR_WIDGET);
	gui_write(gui, shown, GUI_COLOR_TEXT);
}

static void gui_erase(char* const text, const bool is_everything)
{
	size_t size = is_everything ? 0u : strlen(text);
	
	while (size > 0 && ((uint8_t)text[size - 1u] & 0xC0u) == 0x80u) {
		size--;
	}
	
	text[(size > 0) ? (size - 1u) : 0u] = '\0';
}

