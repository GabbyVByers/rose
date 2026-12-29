
/*
 *   Source [map.c]
 */

#include "map.h"
#include "input.h"
#include "memory.h"
#include "settings.h"
#include <assert.h>
#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

constexpr static uint32_t MAP_SYSTEM_COLOR_COUNT = 1u << 24;
constexpr static uint32_t MAP_SYSTEM_COLOR_MASK = MAP_SYSTEM_COLOR_COUNT - 1u;
constexpr static uint32_t MAP_SYSTEM_COLOR_OPAQUE = 0xFF000000u;
constexpr static uint32_t MAP_SYSTEM_COLOR_BRIGHT = 0x00404040u;

constexpr static uint32_t MAP_PALETTE_SPARE = 64u;
constexpr static uint32_t MAP_BORDER_TABLE_SIZE = 256u;
constexpr static uint32_t MAP_NO_PIECE = UINT32_MAX;
constexpr static uint32_t MAP_NO_POINT = UINT32_MAX;
constexpr static uint32_t MAP_NO_BATCH = UINT32_MAX;
constexpr static uint32_t MAP_BATCH_SIZE = 256u;
constexpr static uint32_t MAP_GRAIN_SIZE = 1024u;
constexpr static int MAP_SIDE_COUNT = 4;

constexpr static float MAP_ZOOM_STEP = 1.2f;

constexpr static MATHS_Color MAP_COLOR_OUTER_BORDER = { .r = 0.0f, .g = 0.0f, .b = 0.0f, .a = 1.0f };
constexpr static MATHS_Color MAP_COLOR_INNER_BORDER = { .r = 0.0f, .g = 0.0f, .b = 0.0f, .a = 0.5f };

constexpr static int map_direction_x[MAP_SIDE_COUNT] = { 1, 0, -1, 0 };
constexpr static int map_direction_y[MAP_SIDE_COUNT] = { 0, 1, 0, -1 };

typedef struct {
	uint32_t province;
	uint32_t other;
} map_border;

typedef struct {
	MATHS_Color color;
	MATHS_Color highlight;
	MATHS_Color border_highlight;
	uint32_t group;
} map_layers;

typedef struct {
	uint32_t province;
	bool is_border;
	MATHS_Color color;
} map_highlight;

typedef struct {
	map_highlight* array;
	uint32_t count;
	uint32_t capacity;
} map_highlights;

typedef struct {
	int x;
	int y;
} map_pixel;

typedef struct {
	int left;
	int top;
	int right;
	int bottom;
} map_box;

typedef struct {
	uint32_t first;
	uint32_t count;
} map_range;

typedef struct {
	uint32_t pixel_count;
	map_box box;
	MATHS_Vec2 center;
} map_piece;

typedef struct {
	MATHS_Vec2 point;
	uint32_t beyond;
	bool pinned;
} map_mark;

typedef struct {
	map_layers layers;
	map_box box;
	map_range pieces;
	uint32_t batch;
	uint32_t listed_by;
	bool outdated;
	struct { uint32_t* array; uint32_t count; uint32_t capacity; } neighbours;
	struct { MATHS_Vec2* array; uint32_t count; uint32_t capacity; } fills;
	struct { GPU_Line* array; uint32_t count; uint32_t capacity; } segments;
} map_part;

typedef struct {
	GPU_Buffer* fills;
	GPU_Buffer* segments;
	map_box box;
	bool outdated;
} map_batch;

typedef struct {
	struct { map_piece* array; uint32_t count; uint32_t capacity; } pieces;
	struct { uint32_t* array; uint32_t count; uint32_t capacity; } old_pieces;
	struct { bool* array; uint32_t count; uint32_t capacity; } traced;
	struct { map_mark* array; uint32_t count; uint32_t capacity; } marks;
	struct { MATHS_Vec2* array; uint32_t count; uint32_t capacity; } points;
	struct { uint32_t* array; uint32_t count; uint32_t capacity; } beyond;
	struct { map_range* array; uint32_t count; uint32_t capacity; } loops;
	struct { MATHS_Vec2* array; uint32_t count; uint32_t capacity; } ring;
	struct { map_pixel* array; uint32_t count; uint32_t capacity; } pixels;
	struct { GPU_Vertex* array; uint32_t count; uint32_t capacity; } vertices;
	struct { GPU_Line* array; uint32_t count; uint32_t capacity; } lines;
	struct { GPU_LineStyle* array; uint32_t count; uint32_t capacity; } styles;
} map_scratch;

struct MAP {
	GPU* gpu;
	uint32_t width;
	uint32_t height;
	uint32_t* province_at;
	uint32_t* piece_at;
	uint32_t pieces_numbered;
	uint32_t provinces_traced;
	struct { MAP_Province* array; uint32_t count; uint32_t capacity; } provinces;
	struct { map_part* array; uint32_t count; uint32_t capacity; } parts;
	struct { map_border* array; uint32_t count; uint32_t capacity; } borders;
	struct { uint32_t* array; uint32_t size; } border_table;
	struct { map_batch* array; uint32_t count; uint32_t columns; } batches;
	struct { uint32_t* array; uint32_t count; uint32_t capacity; } outdated;
	map_scratch scratch;
	map_highlights highlights;
	map_highlights drawn_highlights;
	struct { GPU_Texture* texture; uint32_t* pixels; uint32_t size; } palette;
	struct { GPU_Texture* texture; float size; float strength; } grain;
	GPU_Buffer* border_styles;
	float inner_width;
	float outer_width;
	float highlight_extra;
	MATHS_Vec2 position;
	float scale;
	struct { bool wanted; MATHS_Vec2 point; float zoom; } focus;
	bool changed;
};

static float map_clamp_view(float, float, float);
static bool map_same_highlights(const map_highlights*, const map_highlights*);
static void map_recolor(MAP*);
static void map_set_highlight(MAP*, map_highlight, MATHS_Color);
static MATHS_Color map_province_color(const MAP*, uint32_t);
static GPU_LineStyle map_border_style(const MAP*, map_border);
static MATHS_Color map_blended(MATHS_Color, MATHS_Color);
static void map_fit_palette(MAP*);
static GPU_Texture* map_create_grain(GPU*);
static void map_batch_build(MAP*, uint32_t);
static bool map_batch_is_visible(const MAP*, const map_batch*);
static uint32_t map_province_add(MAP*, uint32_t);
static void map_number_provinces(MAP*, const uint32_t*);
static void map_outdate(MAP*, uint32_t);
static bool map_inside(const MAP*, int, int);
static size_t map_pixel_index(const MAP*, int, int);
static uint32_t map_province_index(const MAP*, int, int);
static uint32_t map_piece_index(const MAP*, int, int);
static map_box map_extended(map_box, int, int);
static map_box map_joined(map_box, map_box);
static double map_turn(MATHS_Vec2, MATHS_Vec2, MATHS_Vec2);
static bool map_same_point(MATHS_Vec2, MATHS_Vec2);
static void map_find_pieces(MAP*, uint32_t);
static void map_find_piece(MAP*, uint32_t, int, int);
static void map_outdate_beside_split_corners(MAP*, uint32_t, map_box);
static void map_trace_province(MAP*, uint32_t);
static void map_trace_piece(MAP*, uint32_t, uint32_t);
static void map_trace_outline(MAP*, uint32_t, uint32_t, map_box, int, int);
static void map_list_neighbour(MAP*, uint32_t, int, int);
static void map_pin(map_scratch*, float, float, uint32_t);
static void map_close_outline(MAP*, uint32_t);
static uint32_t map_border_index(MAP*, uint32_t, uint32_t);
static uint32_t map_border_slot(const MAP*, uint32_t, uint32_t);
static void map_grow_border_table(MAP*);
static void map_triangulate_piece(MAP*, uint32_t);
static void map_cut_to_hole(map_scratch*, map_range);
static uint32_t map_leftmost_point(const MATHS_Vec2*, map_range);
static uint32_t map_nearest_cut(const map_scratch*, MATHS_Vec2);
static bool map_can_cut(const map_scratch*, MATHS_Vec2, uint32_t);
static bool map_on_open_segment(MATHS_Vec2, MATHS_Vec2, MATHS_Vec2);
static bool map_segments_cross(MATHS_Vec2, MATHS_Vec2, MATHS_Vec2, MATHS_Vec2);
static bool map_is_ear(const map_scratch*, MATHS_Vec2, MATHS_Vec2, MATHS_Vec2);

/*
 *   API
 */

MAP* MAP_Create(GPU* const gpu, const uint32_t* const pixels, const uint32_t width, const uint32_t height)
{
	const size_t pixel_count = (size_t)width * (size_t)height;
	MAP* const map = MEMORY_CREATE(MAP, 1);
	uint32_t i = 0;
	map->gpu = gpu;
	map->width = width;
	map->height = height;
	map->province_at = MEMORY_CREATE(uint32_t, pixel_count);
	map->piece_at = MEMORY_CREATE(uint32_t, pixel_count);
	map->batches.columns = (width + MAP_BATCH_SIZE - 1u) / MAP_BATCH_SIZE;
	map->batches.count = map->batches.columns * ((height + MAP_BATCH_SIZE - 1u) / MAP_BATCH_SIZE);
	map->batches.array = MEMORY_CREATE(map_batch, map->batches.count);
	map->scale = 1.0f;
	map->focus.wanted = true;
	map->focus.point = (MATHS_Vec2) { .x = (float)width * 0.5f, .y = (float)height * 0.5f };
	map->changed = true;
	map->grain.texture = map_create_grain(gpu);
	map->grain.size = (float)MAP_GRAIN_SIZE;
	map->border_styles = GPU_BufferCreate(gpu, sizeof(GPU_LineStyle));
	map->inner_width = 1.0f;
	map->outer_width = 1.0f;
	map_number_provinces(map, pixels);
	
	for (i = 0; i < map->batches.count; i++) {
		map->batches.array[i].fills = GPU_BufferCreate(gpu, sizeof(GPU_Vertex));
		map->batches.array[i].segments = GPU_BufferCreate(gpu, sizeof(GPU_Line));
	}
	
	for (i = 0; i < map->provinces.count; i++) {
		map_outdate(map, i);
	}
	
	MAP_Refresh(map);
	return map;
}

void MAP_Destroy(MAP* const map)
{
	uint32_t i = 0;
	
	if (map == nullptr) {
		return;
	}
	
	for (i = 0; i < map->parts.count; i++) {
		free(map->parts.array[i].neighbours.array);
		free(map->parts.array[i].fills.array);
		free(map->parts.array[i].segments.array);
	}
	
	for (i = 0; i < map->batches.count; i++) {
		GPU_BufferDestroy(map->batches.array[i].fills);
		GPU_BufferDestroy(map->batches.array[i].segments);
	}
	
	GPU_TextureDestroy(map->palette.texture);
	GPU_TextureDestroy(map->grain.texture);
	GPU_BufferDestroy(map->border_styles);
	free(map->palette.pixels);
	free(map->province_at);
	free(map->piece_at);
	free(map->provinces.array);
	free(map->parts.array);
	free(map->borders.array);
	free(map->border_table.array);
	free(map->batches.array);
	free(map->outdated.array);
	free(map->scratch.pieces.array);
	free(map->scratch.old_pieces.array);
	free(map->scratch.traced.array);
	free(map->scratch.marks.array);
	free(map->scratch.points.array);
	free(map->scratch.beyond.array);
	free(map->scratch.loops.array);
	free(map->scratch.ring.array);
	free(map->scratch.pixels.array);
	free(map->scratch.vertices.array);
	free(map->scratch.lines.array);
	free(map->scratch.styles.array);
	free(map->highlights.array);
	free(map->drawn_highlights.array);
	free(map);
}

void MAP_Update(MAP* const map, const bool has_mouse)
{
	const MATHS_Vec2 window = GPU_FrameSize(map->gpu);
	const float wheel = has_mouse ? input.wheel : 0.0f;
	MATHS_Vec2 position = map->position;
	float scale = map->scale;
	
	if (window.x <= 0.0f || window.y <= 0.0f) {
		return;
	}
	
	if (has_mouse && (input.buttons_held & SDL_BUTTON_MMASK) != 0) {
		position = MATHS_Vec2Add(position, input.mouse_moved);
	}
	
	scale = MATHS_Clamp(scale * powf(MAP_ZOOM_STEP, wheel), settings.zoom_minimum, settings.zoom_maximum);
	position = MATHS_Vec2Add(input.mouse, MATHS_Vec2Scale(MATHS_Vec2Sub(position, input.mouse), scale / map->scale));
	
	if (map->focus.wanted) {
		scale = MATHS_Clamp(map->focus.zoom, settings.zoom_minimum, settings.zoom_maximum);
		position = MATHS_Vec2Sub(MATHS_Vec2Scale(window, 0.5f), MATHS_Vec2Scale(map->focus.point, scale));
		map->focus.wanted = false;
	}
	
	map->scale = scale;
	map->position.x = map_clamp_view(position.x, (float)map->width * scale, window.x);
	map->position.y = map_clamp_view(position.y, (float)map->height * scale, window.y);
}

void MAP_Refresh(MAP* const map)
{
	uint32_t i = 0;
	
	for (i = 0; i < map->outdated.count; i++) {
		map_find_pieces(map, map->outdated.array[i]);
	}
	
	for (i = 0; i < map->outdated.count; i++) {
		map_trace_province(map, map->outdated.array[i]);
	}
	
	map->outdated.count = 0;
	map->pieces_numbered += map->scratch.pieces.count;
	map->scratch.pieces.count = 0;
	map_fit_palette(map);
	
	for (i = 0; i < map->batches.count; i++) {
		if (map->batches.array[i].outdated) {
			map_batch_build(map, i);
		}
	}
}

void MAP_Draw(MAP* const map)
{
	const map_highlights highlights = map->highlights;
	GPU_DrawOptions options = { .texture = nullptr };
	uint32_t i = 0;
	MAP_Refresh(map);
	
	if (map->changed || !map_same_highlights(&map->highlights, &map->drawn_highlights)) {
		map_recolor(map);
	}
	
	map->highlights = map->drawn_highlights;
	map->highlights.count = 0;
	map->drawn_highlights = highlights;
	
	options = (GPU_DrawOptions) {
		.texture = map->palette.texture,
		.detail = map->grain.texture,
		.detail_size = map->grain.size,
		.detail_strength = map->grain.strength,
		.camera = MAP_Camera(map),
	};
	
	for (i = 0; i < map->batches.count; i++) {
		if (map_batch_is_visible(map, &map->batches.array[i])) {
			GPU_TrianglesDraw(map->batches.array[i].fills, options);
		}
	}
	
	if (map->borders.count == 0) {
		return;
	}
	
	GPU_LinesBegin(map->gpu, map->border_styles, options.camera);
	
	for (i = 0; i < map->batches.count; i++) {
		if (map_batch_is_visible(map, &map->batches.array[i])) {
			GPU_LinesDraw(map->batches.array[i].segments);
		}
	}
	
	GPU_LinesEnd(map->gpu);
}

void MAP_SetGrain(MAP* const map, const float size, const float strength)
{
	assert(size > 0.0f);
	map->grain.size = size;
	map->grain.strength = strength;
}

void MAP_SetBorders(MAP* const map, const float inner_width, const float outer_width, const float highlight_extra)
{
	map->changed = map->changed || map->inner_width != inner_width || map->outer_width != outer_width || map->highlight_extra != highlight_extra;
	map->inner_width = inner_width;
	map->outer_width = outer_width;
	map->highlight_extra = highlight_extra;
}

void MAP_Focus(MAP* const map, const MATHS_Vec2 map_point, const float zoom)
{
	map->focus.wanted = true;
	map->focus.point = map_point;
	map->focus.zoom = zoom;
}

float MAP_Zoom(const MAP* const map)
{
	return map->scale;
}

void MAP_Size(const MAP* const map, uint32_t* const out_width, uint32_t* const out_height)
{
	*out_width = map->width;
	*out_height = map->height;
}

GPU_Matrix MAP_Camera(const MAP* const map)
{
	return GPU_FlatCamera(map->gpu, map->position, map->scale);
}

MATHS_Vec2 MAP_ToScreen(const MAP* const map, const MATHS_Vec2 map_point)
{
	return MATHS_Vec2Add(map->position, MATHS_Vec2Scale(map_point, map->scale));
}

MATHS_Vec2 MAP_FromScreen(const MAP* const map, const MATHS_Vec2 screen_point)
{
	return MATHS_Vec2Scale(MATHS_Vec2Sub(screen_point, map->position), 1.0f / map->scale);
}

void MAP_ReadPixels(const MAP* const map, uint32_t* const out_pixels)
{
	const size_t pixel_count = (size_t)map->width * (size_t)map->height;
	size_t i = 0;
	
	for (i = 0; i < pixel_count; i++) {
		const uint32_t province = map->province_at[i];
		out_pixels[i] = (province == MAP_NONE) ? MAP_PIXEL_OCEAN : map->provinces.array[province].system_color;
	}
}

void MAP_Paint(MAP* const map, const uint32_t x, const uint32_t y, const uint32_t province)
{
	const size_t at = (size_t)y * (size_t)map->width + (size_t)x;
	int dx = 0, dy = 0;
	assert(x < map->width && y < map->height && (province == MAP_NONE || province < map->provinces.count));
	
	if (map->province_at[at] == province) {
		return;
	}
	
	map_outdate(map, map->province_at[at]);
	map_outdate(map, province);
	map->province_at[at] = province;
	map->piece_at[at] = MAP_NO_PIECE;
	
	if (province != MAP_NONE) {
		map->parts.array[province].box = map_extended(map->parts.array[province].box, (int)x, (int)y);
	}
	
	for (dy = -1; dy <= 1; dy++) {
		for (dx = -1; dx <= 1; dx++) {
			const int wrapped = ((int)x + dx + (int)map->width) % (int)map->width;
			map_outdate(map, map_province_index(map, wrapped, (int)y + dy));
		}
	}
}

uint32_t MAP_ProvinceCreate(MAP* const map)
{
	uint32_t color = map->provinces.count * 0x9E3779B1u;
	
	do {
		color ^= color << 13;
		color ^= color >> 17;
		color ^= color << 5;
		color |= MAP_SYSTEM_COLOR_BRIGHT;
	} while (MAP_ProvinceFind(map, color) != MAP_NONE);
	
	return map_province_add(map, MAP_SYSTEM_COLOR_OPAQUE | (color & MAP_SYSTEM_COLOR_MASK));
}

uint32_t MAP_ProvinceCount(const MAP* const map)
{
	return map->provinces.count;
}

const MAP_Province* MAP_ProvinceGet(const MAP* const map, const uint32_t province)
{
	assert(province < map->provinces.count);
	return &map->provinces.array[province];
}

uint32_t MAP_ProvinceAt(const MAP* const map, const MATHS_Vec2 screen_point)
{
	const MATHS_Vec2 point = MAP_FromScreen(map, screen_point);
	const bool inside = point.x >= 0.0f && point.y >= 0.0f && point.x < (float)map->width && point.y < (float)map->height;
	return inside ? map->province_at[(size_t)point.y * (size_t)map->width + (size_t)point.x] : MAP_NONE;
}

uint32_t MAP_ProvinceAtPixel(const MAP* const map, const uint32_t x, const uint32_t y)
{
	return (x < map->width && y < map->height) ? map->province_at[(size_t)y * (size_t)map->width + (size_t)x] : MAP_NONE;
}

uint32_t MAP_ProvinceFind(const MAP* const map, const uint32_t system_color)
{
	uint32_t i = 0;
	
	for (i = 0; i < map->provinces.count; i++) {
		if (((map->provinces.array[i].system_color ^ system_color) & MAP_SYSTEM_COLOR_MASK) == 0) {
			return i;
		}
	}
	
	return MAP_NONE;
}

void MAP_ProvinceSetColor(MAP* const map, const uint32_t province, const MATHS_Color color)
{
	assert(province < map->provinces.count);
	map->changed = map->changed || !MATHS_ColorSame(map->parts.array[province].layers.color, color);
	map->parts.array[province].layers.color = color;
}

void MAP_ProvinceSetGroup(MAP* const map, const uint32_t province, const uint32_t group)
{
	assert(province < map->provinces.count);
	map->changed = map->changed || map->parts.array[province].layers.group != group;
	map->parts.array[province].layers.group = group;
}

void MAP_ProvinceHighlight(MAP* const map, const uint32_t province, const MATHS_Color color)
{
	assert(province < map->provinces.count);
	MEMORY_PUSH(&map->highlights, (map_highlight) { .province = province, .is_border = false, .color = color });
}

void MAP_ProvinceHighlightBorder(MAP* const map, const uint32_t province, const MATHS_Color color)
{
	assert(province < map->provinces.count);
	MEMORY_PUSH(&map->highlights, (map_highlight) { .province = province, .is_border = true, .color = color });
}

/*
 *   Internal
 */

static float map_clamp_view(const float position, const float map_size, const float window_size)
{
	return (map_size < window_size) ? ((window_size - map_size) * 0.5f) : MATHS_Clamp(position, window_size - map_size, 0.0f);
}

static bool map_same_highlights(const map_highlights* const a, const map_highlights* const b)
{
	uint32_t i = 0;
	
	if (a->count != b->count) {
		return false;
	}
	
	for (i = 0; i < a->count; i++) {
		const map_highlight* const x = &a->array[i];
		const map_highlight* const y = &b->array[i];
		
		if (x->province != y->province || x->is_border != y->is_border || !MATHS_ColorSame(x->color, y->color)) {
			return false;
		}
	}
	
	return true;
}

static void map_recolor(MAP* const map)
{
	map_scratch* const s = &map->scratch;
	uint32_t i = 0;
	s->styles.count = 0;
	
	for (i = 0; i < map->highlights.count; i++) {
		map_set_highlight(map, map->highlights.array[i], map->highlights.array[i].color);
	}
	
	for (i = 0; i < map->provinces.count; i++) {
		map->palette.pixels[i] = MATHS_ColorPixel(map_province_color(map, i));
	}
	
	for (i = 0; i < map->borders.count; i++) {
		MEMORY_PUSH(&s->styles, map_border_style(map, map->borders.array[i]));
	}
	
	for (i = 0; i < map->highlights.count; i++) {
		map_set_highlight(map, map->highlights.array[i], MATHS_COLOR_CLEAR);
	}
	
	GPU_TextureUpdate(map->palette.texture, map->palette.pixels);
	GPU_BufferUpdate(map->border_styles, s->styles.array, s->styles.count);
	map->changed = false;
}

// ReSharper disable once CppParameterMayBeConstPtrOrRef
static void map_set_highlight(MAP* const map, const map_highlight highlight, const MATHS_Color color)
{
	map_layers* const layers = &map->parts.array[highlight.province].layers;
	
	if (highlight.is_border) {
		layers->border_highlight = color;
	}
	
	else {
		layers->highlight = color;
	}
}

static MATHS_Color map_province_color(const MAP* const map, const uint32_t province)
{
	const uint32_t system_color = map->provinces.array[province].system_color;
	const map_layers* const layers = &map->parts.array[province].layers;
	const MATHS_Color color = MATHS_COLOR_RGBA(
		(uint8_t)(system_color),
		(uint8_t)(system_color >> 8),
		(uint8_t)(system_color >> 16),
		(uint8_t)(system_color >> 24)
	);
	return map_blended(map_blended(color, layers->color), layers->highlight);
}

static GPU_LineStyle map_border_style(const MAP* const map, const map_border border)
{
	const map_layers* const layers = &map->parts.array[border.province].layers;
	const map_layers* const other_layers = (border.other == MAP_NONE) ? layers : &map->parts.array[border.other].layers;
	const bool is_inner = border.other != MAP_NONE && layers->group == other_layers->group;
	const bool is_highlighted = layers->border_highlight.a > 0.0f || other_layers->border_highlight.a > 0.0f;
	const MATHS_Color color = is_inner ? MAP_COLOR_INNER_BORDER : MAP_COLOR_OUTER_BORDER;
	const float width = is_inner ? map->inner_width : map->outer_width;
	return (GPU_LineStyle) {
		.color = map_blended(map_blended(color, layers->border_highlight), other_layers->border_highlight),
		.width = is_highlighted ? (width + map->highlight_extra) : width,
	};
}

static MATHS_Color map_blended(const MATHS_Color under, const MATHS_Color over)
{
	const float under_alpha = under.a * (1.0f - over.a);
	const float alpha = over.a + under_alpha;
	
	if (alpha <= 0.0f) {
		return MATHS_COLOR_CLEAR;
	}
	
	return (MATHS_Color) {
		.r = (over.r * over.a + under.r * under_alpha) / alpha,
		.g = (over.g * over.a + under.g * under_alpha) / alpha,
		.b = (over.b * over.a + under.b * under_alpha) / alpha,
		.a = alpha,
	};
}

static void map_fit_palette(MAP* const map)
{
	const uint32_t count = map->provinces.count;
	uint32_t size = 1, i = 0;
	
	if (map->palette.texture != nullptr && count <= map->palette.size * map->palette.size) {
		return;
	}
	
	while (size * size < count + count / 2u + MAP_PALETTE_SPARE) {
		size++;
	}
	
	GPU_TextureDestroy(map->palette.texture);
	free(map->palette.pixels);
	map->palette.texture = GPU_TextureCreate(map->gpu, size, size, false);
	map->palette.pixels = MEMORY_CREATE(uint32_t, (size_t)size * (size_t)size);
	map->palette.size = size;
	map->changed = true;
	
	for (i = 0; i < map->batches.count; i++) {
		map->batches.array[i].outdated = true;
	}
}

static GPU_Texture* map_create_grain(GPU* const gpu)
{
	const uint32_t count = MAP_GRAIN_SIZE * MAP_GRAIN_SIZE;
	uint32_t* const pixels = MEMORY_CREATE(uint32_t, count);
	GPU_Texture* const texture = GPU_TextureCreate(gpu, MAP_GRAIN_SIZE, MAP_GRAIN_SIZE, true);
	uint32_t noise = 1, i = 0;
	
	for (i = 0; i < count; i++) {
		noise ^= noise << 13;
		noise ^= noise >> 17;
		noise ^= noise << 5;
		pixels[i] = 0xFF000000u | (noise >> 24) * 0x00010101u;
	}
	
	GPU_TextureUpdate(texture, pixels);
	free(pixels);
	return texture;
}

static void map_batch_build(MAP* const map, const uint32_t index)
{
	map_batch* const batch = &map->batches.array[index];
	map_scratch* const s = &map->scratch;
	const uint32_t size = map->palette.size;
	uint32_t i = 0, k = 0;
	batch->box = (map_box) { .left = INT_MAX, .top = INT_MAX, .right = -1, .bottom = -1 };
	batch->outdated = false;
	s->vertices.count = 0;
	s->lines.count = 0;
	
	for (i = 0; i < map->parts.count; i++) {
		const map_part* const part = &map->parts.array[i];
		const MATHS_Vec2 texcoords = { .x = ((float)(i % size) + 0.5f) / (float)size, .y = ((float)(i / size) + 0.5f) / (float)size };
		
		if (part->batch != index) {
			continue;
		}
		
		batch->box = map_joined(batch->box, part->box);
		
		for (k = 0; k < part->fills.count; k++) {
			MEMORY_PUSH(&s->vertices, (GPU_Vertex) {
				.position = part->fills.array[k],
				.texcoords = texcoords,
				.color = MATHS_COLOR_WHITE,
			});
		}
		
		for (k = 0; k < part->segments.count; k++) {
			MEMORY_PUSH(&s->lines, part->segments.array[k]);
		}
	}
	
	GPU_BufferUpdate(batch->fills, s->vertices.array, s->vertices.count);
	GPU_BufferUpdate(batch->segments, s->lines.array, s->lines.count);
}

static bool map_batch_is_visible(const MAP* const map, const map_batch* const batch)
{
	const MATHS_Vec2 window = GPU_FrameSize(map->gpu);
	const MATHS_Vec2 from = MAP_ToScreen(map, (MATHS_Vec2) { .x = (float)batch->box.left, .y = (float)batch->box.top });
	const MATHS_Vec2 to = MAP_ToScreen(map, (MATHS_Vec2) { .x = (float)(batch->box.right + 1), .y = (float)(batch->box.bottom + 1) });
	const float margin = fmaxf(map->inner_width, map->outer_width) + map->highlight_extra;
	return to.x >= -margin && to.y >= -margin && from.x <= window.x + margin && from.y <= window.y + margin;
}

static uint32_t map_province_add(MAP* const map, const uint32_t system_color)
{
	const uint32_t province = map->provinces.count;
	MEMORY_PUSH(&map->provinces, (MAP_Province) { .system_color = system_color });
	MEMORY_PUSH(&map->parts, (map_part) {
		.layers = { .group = province },
		.box = { .left = INT_MAX, .top = INT_MAX, .right = -1, .bottom = -1 },
		.batch = MAP_NO_BATCH,
	});
	map->changed = true;
	return province;
}

static void map_number_provinces(MAP* const map, const uint32_t* const pixels)
{
	uint32_t* const numbers = MEMORY_CREATE(uint32_t, MAP_SYSTEM_COLOR_COUNT);
	int x = 0, y = 0;
	
	for (y = 0; y < (int)map->height; y++) {
		for (x = 0; x < (int)map->width; x++) {
			const size_t at = map_pixel_index(map, x, y);
			const uint32_t color = pixels[at];
			map->province_at[at] = MAP_NONE;
			map->piece_at[at] = MAP_NO_PIECE;
			
			if (color != MAP_PIXEL_OCEAN) {
				uint32_t* const number = &numbers[color & MAP_SYSTEM_COLOR_MASK];
				map_part* part = nullptr;
				
				if (*number == 0) {
					*number = map_province_add(map, color) + 1u;
				}
				
				part = &map->parts.array[*number - 1u];
				part->box = map_extended(part->box, x, y);
				map->province_at[at] = *number - 1u;
			}
		}
	}
	
	free(numbers);
}

static void map_outdate(MAP* const map, const uint32_t province)
{
	if (province != MAP_NONE && !map->parts.array[province].outdated) {
		map->parts.array[province].outdated = true;
		MEMORY_PUSH(&map->outdated, province);
	}
}

static bool map_inside(const MAP* const map, const int x, const int y)
{
	return x >= 0 && y >= 0 && x < (int)map->width && y < (int)map->height;
}

static size_t map_pixel_index(const MAP* const map, const int x, const int y)
{
	return (size_t)y * (size_t)map->width + (size_t)x;
}

static uint32_t map_province_index(const MAP* const map, const int x, const int y)
{
	return map_inside(map, x, y) ? map->province_at[map_pixel_index(map, x, y)] : MAP_NONE;
}

static uint32_t map_piece_index(const MAP* const map, const int x, const int y)
{
	return map_inside(map, x, y) ? map->piece_at[map_pixel_index(map, x, y)] : MAP_NO_PIECE;
}

static map_box map_extended(const map_box box, const int x, const int y)
{
	return (map_box) {
		.left = (x < box.left) ? x : box.left,
		.top = (y < box.top) ? y : box.top,
		.right = (x > box.right) ? x : box.right,
		.bottom = (y > box.bottom) ? y : box.bottom,
	};
}

static map_box map_joined(const map_box a, const map_box b)
{
	return (map_box) {
		.left = (b.left < a.left) ? b.left : a.left,
		.top = (b.top < a.top) ? b.top : a.top,
		.right = (b.right > a.right) ? b.right : a.right,
		.bottom = (b.bottom > a.bottom) ? b.bottom : a.bottom,
	};
}

static double map_turn(const MATHS_Vec2 a, const MATHS_Vec2 b, const MATHS_Vec2 c)
{
	return ((double)b.x - a.x) * ((double)c.y - b.y) - ((double)b.y - a.y) * ((double)c.x - b.x);
}

static bool map_same_point(const MATHS_Vec2 a, const MATHS_Vec2 b)
{
	return a.x == b.x && a.y == b.y;
}

static void map_find_pieces(MAP* const map, const uint32_t province)
{
	map_part* const part = &map->parts.array[province];
	map_scratch* const s = &map->scratch;
	const map_box box = part->box;
	const uint32_t box_width = (box.right < box.left) ? 0u : (uint32_t)(box.right - box.left + 1);
	const uint32_t box_height = (box.bottom < box.top) ? 0u : (uint32_t)(box.bottom - box.top + 1);
	map_box tight = { .left = INT_MAX, .top = INT_MAX, .right = -1, .bottom = -1 };
	uint32_t i = 0;
	int x = 0, y = 0;
	part->pieces = (map_range) { .first = s->pieces.count, .count = 0 };
	s->old_pieces.count = box_width * box_height;
	MEMORY_RESERVE(&s->old_pieces);
	
	for (y = box.top; y <= box.bottom; y++) {
		const size_t row = map_pixel_index(map, box.left, y);
		const uint32_t* const province_at = &map->province_at[row];
		uint32_t* const piece_at = &map->piece_at[row];
		uint32_t* const old_piece_at = &s->old_pieces.array[(uint32_t)(y - box.top) * box_width];
		
		for (i = 0; i < box_width; i++) {
			if (province_at[i] == province) {
				old_piece_at[i] = piece_at[i];
				piece_at[i] = MAP_NO_PIECE;
			}
		}
	}
	
	for (y = box.top; y <= box.bottom; y++) {
		const size_t row = map_pixel_index(map, 0, y);
		
		for (x = box.left; x <= box.right; x++) {
			if (map->province_at[row + (size_t)x] == province && map->piece_at[row + (size_t)x] == MAP_NO_PIECE) {
				map_find_piece(map, province, x, y);
			}
		}
	}
	
	part->pieces.count = s->pieces.count - part->pieces.first;
	map_outdate_beside_split_corners(map, province, box);
	
	for (i = 0; i < part->pieces.count; i++) {
		tight = map_joined(tight, s->pieces.array[part->pieces.first + i].box);
	}
	
	part->box = tight;
}

static void map_find_piece(MAP* const map, const uint32_t province, const int x, const int y)
{
	map_scratch* const s = &map->scratch;
	const uint32_t self = map->pieces_numbered + s->pieces.count;
	map_box box = { .left = x, .top = y, .right = x, .bottom = y };
	uint64_t sum_x = 0, sum_y = 0;
	uint32_t i = 0;
	int side = 0;
	s->pixels.count = 0;
	map->piece_at[map_pixel_index(map, x, y)] = self;
	MEMORY_PUSH(&s->pixels, (map_pixel) { .x = x, .y = y });
	
	for (i = 0; i < s->pixels.count; i++) {
		const map_pixel pixel = s->pixels.array[i];
		box = map_extended(box, pixel.x, pixel.y);
		sum_x += (uint64_t)pixel.x;
		sum_y += (uint64_t)pixel.y;
		
		for (side = 0; side < MAP_SIDE_COUNT; side++) {
			const map_pixel next = { .x = pixel.x + map_direction_x[side], .y = pixel.y + map_direction_y[side] };
			
			if (map_province_index(map, next.x, next.y) == province && map_piece_index(map, next.x, next.y) == MAP_NO_PIECE) {
				map->piece_at[map_pixel_index(map, next.x, next.y)] = self;
				MEMORY_PUSH(&s->pixels, next);
			}
		}
	}
	
	MEMORY_PUSH(&s->pieces, (map_piece) {
		.pixel_count = s->pixels.count,
		.box = box,
		.center = {
			.x = (float)((double)sum_x / (double)s->pixels.count + 0.5),
			.y = (float)((double)sum_y / (double)s->pixels.count + 0.5),
		},
	});
}

static void map_outdate_beside_split_corners(MAP* const map, const uint32_t province, const map_box box)
{
	const size_t box_width = (box.right < box.left) ? 0u : (size_t)(box.right - box.left + 1);
	int y = 0;
	
	for (y = box.top; y < box.bottom; y++) {
		const size_t row = map_pixel_index(map, box.left, y);
		const uint32_t* const upper = &map->province_at[row];
		const uint32_t* const lower = &map->province_at[row + map->width];
		const uint32_t* const upper_piece = &map->piece_at[row];
		const uint32_t* const lower_piece = &map->piece_at[row + map->width];
		const uint32_t* const upper_old = &map->scratch.old_pieces.array[(size_t)(y - box.top) * box_width];
		const uint32_t* const lower_old = &upper_old[box_width];
		size_t i = 0;
		
		for (i = 0; i + 1u < box_width; i++) {
			const bool falling = upper[i] == province && lower[i + 1u] == province && upper[i + 1u] != province && lower[i] != province;
			const bool rising = upper[i] != province && lower[i + 1u] != province && upper[i + 1u] == province && lower[i] == province;
			
			if (falling && (upper_old[i] == lower_old[i + 1u]) != (upper_piece[i] == lower_piece[i + 1u])) {
				map_outdate(map, upper[i + 1u]);
				map_outdate(map, lower[i]);
			}
			
			if (rising && (upper_old[i + 1u] == lower_old[i]) != (upper_piece[i + 1u] == lower_piece[i])) {
				map_outdate(map, upper[i]);
				map_outdate(map, lower[i + 1u]);
			}
		}
	}
}

static void map_trace_province(MAP* const map, const uint32_t index)
{
	MAP_Province* const province = &map->provinces.array[index];
	map_part* const part = &map->parts.array[index];
	uint32_t largest = 0, i = 0;
	map->provinces_traced++;
	part->outdated = false;
	part->neighbours.count = 0;
	part->fills.count = 0;
	part->segments.count = 0;
	province->area = 0;
	province->coastal = false;
	province->piece_count = part->pieces.count;
	province->box = (MAP_Box) { .left = 0, .top = 0, .right = 0, .bottom = 0 };
	
	for (i = 0; i < part->pieces.count; i++) {
		const map_piece piece = map->scratch.pieces.array[part->pieces.first + i];
		province->area += piece.pixel_count;
		map_trace_piece(map, index, part->pieces.first + i);
		map_triangulate_piece(map, index);
		
		if (piece.pixel_count > largest) {
			largest = piece.pixel_count;
			province->center = piece.center;
		}
	}
	
	if (part->pieces.count > 0) {
		province->box = (MAP_Box) {
			.left = (uint32_t)part->box.left,
			.top = (uint32_t)part->box.top,
			.right = (uint32_t)part->box.right + 1u,
			.bottom = (uint32_t)part->box.bottom + 1u,
		};
		
		if (part->batch == MAP_NO_BATCH) {
			const uint32_t column = (uint32_t)(part->box.left + part->box.right) / 2u / MAP_BATCH_SIZE;
			const uint32_t row = (uint32_t)(part->box.top + part->box.bottom) / 2u / MAP_BATCH_SIZE;
			part->batch = row * map->batches.columns + column;
		}
	}
	
	if (part->batch != MAP_NO_BATCH) {
		map->batches.array[part->batch].outdated = true;
	}
	
	province->neighbours.array = part->neighbours.array;
	province->neighbours.count = part->neighbours.count;
}

static void map_trace_piece(MAP* const map, const uint32_t province, const uint32_t index)
{
	map_scratch* const s = &map->scratch;
	const uint32_t self = map->pieces_numbered + index;
	const map_box box = s->pieces.array[index].box;
	const uint32_t box_width = (uint32_t)(box.right - box.left + 1), box_height = (uint32_t)(box.bottom - box.top + 1);
	int x = 0, y = 0;
	s->points.count = 0;
	s->beyond.count = 0;
	s->loops.count = 0;
	s->traced.count = box_width * box_height;
	MEMORY_RESERVE(&s->traced);
	memset(s->traced.array, 0, s->traced.count * sizeof(*s->traced.array));
	
	for (y = box.top; y <= box.bottom; y++) {
		for (x = box.left; x <= box.right; x++) {
			const bool top_side = map_piece_index(map, x, y) == self && map_piece_index(map, x, y - 1) != self;
			
			if (top_side && !s->traced.array[(uint32_t)(y - box.top) * box_width + (uint32_t)(x - box.left)]) {
				map_trace_outline(map, province, self, box, x, y);
			}
		}
	}
}

static void map_trace_outline(MAP* const map, const uint32_t province, const uint32_t self, const map_box box,
	const int start_x, const int start_y)
{
	map_scratch* const s = &map->scratch;
	const uint32_t box_width = (uint32_t)(box.right - box.left + 1);
	int x = start_x, y = start_y, side = 0;
	s->marks.count = 0;
	
	do {
		const int left = (side + MAP_SIDE_COUNT - 1) % MAP_SIDE_COUNT;
		const int right = (side + 1) % MAP_SIDE_COUNT;
		const map_pixel forward = { .x = map_direction_x[side], .y = map_direction_y[side] };
		const map_pixel outward = { .x = map_direction_x[left], .y = map_direction_y[left] };
		const uint32_t beside = map_piece_index(map, x + outward.x, y + outward.y);
		const uint32_t ahead = map_piece_index(map, x + forward.x, y + forward.y);
		const uint32_t across = map_piece_index(map, x + outward.x + forward.x, y + outward.y + forward.y);
		const uint32_t province_beside = map_province_index(map, x + outward.x, y + outward.y);
		const uint32_t province_ahead = map_province_index(map, x + forward.x, y + forward.y);
		const uint32_t province_across = map_province_index(map, x + outward.x + forward.x, y + outward.y + forward.y);
		const MATHS_Vec2 middle = {
			.x = (float)x + 0.5f + 0.5f * (float)outward.x,
			.y = (float)y + 0.5f + 0.5f * (float)outward.y,
		};
		const MATHS_Vec2 corner = {
			.x = middle.x + 0.5f * (float)forward.x,
			.y = middle.y + 0.5f * (float)forward.y,
		};
		
		if (side == 0) {
			s->traced.array[(uint32_t)(y - box.top) * box_width + (uint32_t)(x - box.left)] = true;
		}
		
		map_list_neighbour(map, province, x + outward.x, y + outward.y);
		MEMORY_PUSH(&s->marks, (map_mark) { .point = middle, .beyond = province_beside, .pinned = false });
		
		if (ahead == self && across == self) {
			x += outward.x + forward.x;
			y += outward.y + forward.y;
			side = left;
		}
		
		else if (ahead == self) {
			if (beside != across) {
				map_pin(s, corner.x, corner.y, province_across);
			}
			
			x += forward.x;
			y += forward.y;
		}
		
		else {
			if (beside != ahead || (across != beside && across != self)) {
				if (across == self) {
					map_pin(s, corner.x - 0.25f * (float)(forward.x + outward.x), corner.y - 0.25f * (float)(forward.y + outward.y), province_ahead);
				}
				
				else if (beside == ahead && beside != MAP_NO_PIECE) {
					const float dx = 0.25f * (float)(forward.x - outward.x);
					const float dy = 0.25f * (float)(forward.y - outward.y);
					map_pin(s, corner.x - dx, corner.y - dy, province_across);
					map_pin(s, corner.x + dx, corner.y + dy, province_ahead);
				}
				
				else {
					map_pin(s, corner.x, corner.y, province_ahead);
				}
			}
			
			side = right;
		}
	} while (x != start_x || y != start_y || side != 0);
	
	map_close_outline(map, province);
}

static void map_list_neighbour(MAP* const map, const uint32_t self, const int x, const int y)
{
	const uint32_t other = map_province_index(map, (x + (int)map->width) % (int)map->width, y);
	
	if (y < 0 || y >= (int)map->height) {
		return;
	}
	
	if (other == MAP_NONE) {
		map->provinces.array[self].coastal = true;
	}
	
	else if (other != self && map->parts.array[other].listed_by != map->provinces_traced) {
		map->parts.array[other].listed_by = map->provinces_traced;
		MEMORY_PUSH(&map->parts.array[self].neighbours, other);
	}
}

static void map_pin(map_scratch* const s, const float x, const float y, const uint32_t beyond)
{
	MEMORY_PUSH(&s->marks, (map_mark) { .point = { .x = x, .y = y }, .beyond = beyond, .pinned = true });
}

static void map_close_outline(MAP* const map, const uint32_t province)
{
	map_scratch* const s = &map->scratch;
	map_part* const part = &map->parts.array[province];
	const uint32_t first = s->points.count, count = s->marks.count;
	uint32_t border = MAP_NONE, i = 0;
	
	for (i = 0; i < count; i++) {
		const map_mark mark = s->marks.array[i];
		const MATHS_Vec2 previous = s->marks.array[(i + count - 1u) % count].point;
		const MATHS_Vec2 next = s->marks.array[(i + 1u) % count].point;
		
		if (mark.pinned || map_turn(previous, mark.point, next) != 0.0) {
			MEMORY_PUSH(&s->points, mark.point);
			MEMORY_PUSH(&s->beyond, mark.beyond);
		}
	}
	
	for (i = first; i < s->points.count; i++) {
		const MATHS_Vec2 to = s->points.array[(i + 1u < s->points.count) ? (i + 1u) : first];
		const uint32_t beyond = s->beyond.array[i];
		
		if (beyond == MAP_NONE || beyond > province) {
			if (border == MAP_NONE || beyond != map->borders.array[border].other) {
				border = map_border_index(map, province, beyond);
			}
			
			MEMORY_PUSH(&part->segments, (GPU_Line) { .from = s->points.array[i], .to = to, .style = border });
		}
	}
	
	MEMORY_PUSH(&s->loops, (map_range) { .first = first, .count = s->points.count - first });
}

static uint32_t map_border_index(MAP* const map, const uint32_t province, const uint32_t other)
{
	uint32_t slot = 0;
	
	if (map->borders.count * 2u >= map->border_table.size) {
		map_grow_border_table(map);
	}
	
	slot = map_border_slot(map, province, other);
	
	if (map->border_table.array[slot] == MAP_NONE) {
		map->border_table.array[slot] = map->borders.count;
		map->changed = true;
		MEMORY_PUSH(&map->borders, (map_border) { .province = province, .other = other });
	}
	
	return map->border_table.array[slot];
}

static uint32_t map_border_slot(const MAP* const map, const uint32_t province, const uint32_t other)
{
	const uint32_t mask = map->border_table.size - 1u;
	const uint32_t mixed = (province * 0x9E3779B1u) ^ (other * 0x85EBCA77u);
	uint32_t slot = (mixed ^ (mixed >> 15)) & mask;
	
	for (;;) {
		const uint32_t border = map->border_table.array[slot];
		
		if (border == MAP_NONE || (map->borders.array[border].province == province && map->borders.array[border].other == other)) {
			return slot;
		}
		
		slot = (slot + 1u) & mask;
	}
}

static void map_grow_border_table(MAP* const map)
{
	const uint32_t size = (map->border_table.size > 0) ? (map->border_table.size * 2u) : MAP_BORDER_TABLE_SIZE;
	uint32_t i = 0;
	free(map->border_table.array);
	map->border_table.array = MEMORY_CREATE(uint32_t, size);
	map->border_table.size = size;
	
	for (i = 0; i < size; i++) {
		map->border_table.array[i] = MAP_NONE;
	}
	
	for (i = 0; i < map->borders.count; i++) {
		map->border_table.array[map_border_slot(map, map->borders.array[i].province, map->borders.array[i].other)] = i;
	}
}

static void map_triangulate_piece(MAP* const map, const uint32_t province)
{
	map_scratch* const s = &map->scratch;
	map_part* const part = &map->parts.array[province];
	const MATHS_Vec2* const points = s->points.array;
	map_range* const loops = s->loops.array;
	uint32_t i = 0, k = 0, before = 0, rejected = 0;
	s->ring.count = 0;
	
	for (i = 0; i < loops[0].count; i++) {
		MEMORY_PUSH(&s->ring, points[i]);
	}
	
	for (i = 1; i < s->loops.count; i++) {
		for (k = i + 1u; k < s->loops.count; k++) {
			if (points[map_leftmost_point(points, loops[k])].x < points[map_leftmost_point(points, loops[i])].x) {
				const map_range swapped = loops[i];
				loops[i] = loops[k];
				loops[k] = swapped;
			}
		}
		
		map_cut_to_hole(s, loops[i]);
	}
	
	while (s->ring.count > 2 && rejected <= s->ring.count) {
		MATHS_Vec2* const ring = s->ring.array;
		const uint32_t count = s->ring.count, tip = (before + 1u) % count, after = (before + 2u) % count;
		
		if (map_is_ear(s, ring[before], ring[tip], ring[after])) {
			MEMORY_PUSH(&part->fills, ring[before]);
			MEMORY_PUSH(&part->fills, ring[tip]);
			MEMORY_PUSH(&part->fills, ring[after]);
			memmove(&ring[tip], &ring[tip + 1u], (count - tip - 1u) * sizeof(*ring));
			s->ring.count--;
			before = tip % s->ring.count;
			rejected = 0;
		}
		
		else {
			before = tip;
			rejected++;
		}
	}
	
	assert(s->ring.count <= 2);
}

static void map_cut_to_hole(map_scratch* const s, const map_range hole)
{
	const MATHS_Vec2* const points = s->points.array;
	const uint32_t start = map_leftmost_point(points, hole);
	const uint32_t best = map_nearest_cut(s, points[start]);
	const uint32_t added = hole.count + 2u, tail = s->ring.count - best - 1u;
	uint32_t i = 0;
	assert(best != MAP_NO_POINT);
	
	for (i = 0; i < added; i++) {
		MEMORY_PUSH(&s->ring, (MATHS_Vec2) { .x = 0.0f, .y = 0.0f });
	}
	
	memmove(&s->ring.array[best + 1u + added], &s->ring.array[best + 1u], tail * sizeof(*s->ring.array));
	
	for (i = 0; i <= hole.count; i++) {
		s->ring.array[best + 1u + i] = points[hole.first + (start - hole.first + i) % hole.count];
	}
	
	s->ring.array[best + added] = s->ring.array[best];
}

static uint32_t map_leftmost_point(const MATHS_Vec2* const points, const map_range loop)
{
	uint32_t leftmost = loop.first, i = 0;
	
	for (i = loop.first; i < loop.first + loop.count; i++) {
		if (points[i].x < points[leftmost].x) {
			leftmost = i;
		}
	}
	
	return leftmost;
}

static uint32_t map_nearest_cut(const map_scratch* const s, const MATHS_Vec2 from)
{
	uint32_t best = MAP_NO_POINT, i = 0;
	double best_distance = DBL_MAX;
	
	for (i = 0; i < s->ring.count; i++) {
		const MATHS_Vec2 to = s->ring.array[i];
		const double dx = (double)to.x - from.x, dy = (double)to.y - from.y;
		const double distance = dx * dx + dy * dy;
		
		if (to.x < from.x && distance < best_distance && map_can_cut(s, from, i)) {
			best = i;
			best_distance = distance;
		}
	}
	
	return best;
}

static bool map_can_cut(const map_scratch* const s, const MATHS_Vec2 from, const uint32_t i)
{
	const MATHS_Vec2* const ring = s->ring.array;
	const uint32_t count = s->ring.count;
	const MATHS_Vec2 to = ring[i];
	const MATHS_Vec2 before = ring[(i + count - 1u) % count];
	const MATHS_Vec2 after = ring[(i + 1u) % count];
	const bool right_of_before = map_turn(before, to, from) > 0.0;
	const bool right_of_after = map_turn(to, after, from) > 0.0;
	const bool convex = map_turn(before, to, after) >= 0.0;
	uint32_t k = 0;
	
	if (convex ? !(right_of_before && right_of_after) : !(right_of_before || right_of_after)) {
		return false;
	}
	
	for (k = 0; k < count; k++) {
		const MATHS_Vec2 c = ring[k], d = ring[(k + 1u) % count];
		
		if (map_on_open_segment(from, to, c) || map_segments_cross(from, to, c, d)) {
			return false;
		}
	}
	
	return true;
}

static bool map_on_open_segment(const MATHS_Vec2 a, const MATHS_Vec2 b, const MATHS_Vec2 p)
{
	const double along = ((double)p.x - a.x) * ((double)b.x - a.x) + ((double)p.y - a.y) * ((double)b.y - a.y);
	const double whole = ((double)b.x - a.x) * ((double)b.x - a.x) + ((double)b.y - a.y) * ((double)b.y - a.y);
	return map_turn(a, b, p) == 0.0 && along > 0.0 && along < whole;
}

static bool map_segments_cross(const MATHS_Vec2 a, const MATHS_Vec2 b, const MATHS_Vec2 c, const MATHS_Vec2 d)
{
	return map_turn(a, b, c) * map_turn(a, b, d) < 0.0 && map_turn(c, d, a) * map_turn(c, d, b) < 0.0;
}

static bool map_is_ear(const map_scratch* const s, const MATHS_Vec2 a, const MATHS_Vec2 tip, const MATHS_Vec2 c)
{
	const float left = fminf(fminf(a.x, tip.x), c.x), right = fmaxf(fmaxf(a.x, tip.x), c.x);
	const float top = fminf(fminf(a.y, tip.y), c.y), bottom = fmaxf(fmaxf(a.y, tip.y), c.y);
	uint32_t i = 0;
	
	if (map_turn(a, tip, c) <= 0.0) {
		return false;
	}
	
	for (i = 0; i < s->ring.count; i++) {
		const MATHS_Vec2 p = s->ring.array[i];
		const bool near = p.x >= left && p.x <= right && p.y >= top && p.y <= bottom;
		const bool covered = near && map_turn(a, tip, p) >= 0.0 && map_turn(tip, c, p) >= 0.0 && map_turn(c, a, p) >= 0.0;
		
		if (covered && !map_same_point(p, a) && !map_same_point(p, tip) && !map_same_point(p, c)) {
			return false;
		}
	}
	
	return true;
}

