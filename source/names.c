
/*
 *   Source [names.c]
 */

#include "names.h"
#include "atlas.h"
#include "memory.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

constexpr static float NAMES_FONT_SIZE = 64.0f;
constexpr static uint32_t NAMES_REACH = 16u;
constexpr static float NAMES_WIDTH = 2.1f;
constexpr static float NAMES_HEIGHT = 0.9f;
constexpr static float NAMES_HEIGHT_MAXIMUM = 72.0f;
constexpr static MATHS_Color NAMES_COLOR = { .r = 0.07f, .g = 0.055f, .b = 0.05f, .a = 1.0f };
constexpr static MATHS_Color NAMES_OUTLINE_COLOR = { .r = 1.0f, .g = 0.98f, .b = 0.93f, .a = 1.0f };

typedef struct {
	MATHS_Vec2 center;
	float length;
	float thickness;
	float tilt;
} names_place;

struct NAMES {
	ATLAS* atlas;
	GPU_Buffer* buffer;
	struct { uint32_t version; float size; float smallest; } written;
	struct { GPU_Vertex* array; uint32_t count; uint32_t capacity; } vertices;
	struct { uint32_t* array; uint32_t count; uint32_t capacity; } piece;
	struct { bool* array; uint32_t count; uint32_t capacity; } is_measured;
	struct { MATHS_Vec2* array; uint32_t count; uint32_t capacity; } row_ends;
};

static void names_write_all(NAMES*, const SCENARIO*);
static names_place names_measure_piece(NAMES*, const SCENARIO*, uint32_t);
static float names_longest_tilt(NAMES*, const MAP*, uint32_t);
static void names_capitalize(char*);
static void names_write(NAMES*, names_place, const char*);
static float names_edge(float);

/*
 *   API
 */

NAMES* NAMES_Create(GPU* const gpu, const char* const font)
{
	NAMES* const names = MEMORY_CREATE(NAMES, 1);
	names->atlas = ATLAS_Create(gpu, (ATLAS_Options) {
		.font = font,
		.size = NAMES_FONT_SIZE,
		.reach = NAMES_REACH,
	});
	names->buffer = GPU_BufferCreate(gpu, sizeof(GPU_Vertex));
	return names;
}

void NAMES_Destroy(NAMES* const names)
{
	if (names == nullptr) {
		return;
	}
	
	ATLAS_Destroy(names->atlas);
	GPU_BufferDestroy(names->buffer);
	free(names->vertices.array);
	free(names->piece.array);
	free(names->is_measured.array);
	free(names->row_ends.array);
	free(names);
}

void NAMES_Draw(NAMES* const names, const SCENARIO* const scenario)
{
	const bool is_same_map = names->written.version == scenario->version;
	const bool is_same_size = names->written.size == settings.names_size && names->written.smallest == settings.names_smallest;
	const GPU_LetterOptions ink = {
		.texture = ATLAS_Texture(names->atlas),
		.color = NAMES_COLOR,
		.edge = names_edge(0.0f),
		.camera = MAP_Camera(scenario->map),
	};
	GPU_LetterOptions outline = ink;
	outline.color = NAMES_OUTLINE_COLOR;
	outline.edge = names_edge(settings.outline_thickness);
	
	if (!is_same_map || !is_same_size) {
		names_write_all(names, scenario);
	}
	
	if (settings.has_outlines) {
		GPU_LettersDraw(names->buffer, outline);
	}
	
	GPU_LettersDraw(names->buffer, ink);
}

/*
 *   Internal
 */

static void names_write_all(NAMES* const names, const SCENARIO* const scenario)
{
	const WORLD* const world = scenario->world;
	uint32_t i = 0;
	names->written.version = scenario->version;
	names->written.size = settings.names_size;
	names->written.smallest = settings.names_smallest;
	names->vertices.count = 0;
	names->is_measured.count = 0;
	
	for (i = 0; i < world->provinces.count; i++) {
		MEMORY_PUSH(&names->is_measured, false);
	}
	
	for (i = 0; i < world->countries.count; i++) {
		const uint32_t capital = SCENARIO_CountryCapital(scenario, i);
		
		if (capital != WORLD_NONE) {
			WORLD_Country country = world->countries.array[i];
			names_capitalize(country.name);
			names_write(names, names_measure_piece(names, scenario, capital), country.name);
		}
	}
	
	GPU_BufferUpdate(names->buffer, names->vertices.array, names->vertices.count);
}

static names_place names_measure_piece(NAMES* const names, const SCENARIO* const scenario, const uint32_t first)
{
	const MAP* const map = scenario->map;
	const WORLD_Province* const provinces = scenario->world->provinces.array;
	double total = 0.0, x = 0.0, y = 0.0, xx = 0.0, xy = 0.0, yy = 0.0, middle = 0.0, stretch = 0.0;
	uint32_t width = 0, height = 0, i = 0, k = 0;
	MAP_Size(map, &width, &height);
	names->piece.count = 0;
	MEMORY_PUSH(&names->piece, first);
	names->is_measured.array[first] = true;
	
	for (i = 0; i < names->piece.count; i++) {
		const MAP_Province* const province = MAP_ProvinceGet(map, names->piece.array[i]);
		const double area = (double)province->area, px = (double)province->center.x, py = (double)province->center.y;
		total += area;
		x += area * px;
		y += area * py;
		xx += area * (px * px + area / 12.0);
		xy += area * px * py;
		yy += area * (py * py + area / 12.0);
		
		for (k = 0; k < province->neighbours.count; k++) {
			const uint32_t neighbour = province->neighbours.array[k];
			const bool is_owned = provinces[neighbour].owner == provinces[first].owner;
			const bool is_wrapped = fabsf(MAP_ProvinceGet(map, neighbour)->center.x - province->center.x) > (float)width * 0.5f;
			
			if (is_owned && !is_wrapped && !names->is_measured.array[neighbour]) {
				MEMORY_PUSH(&names->piece, neighbour);
				names->is_measured.array[neighbour] = true;
			}
		}
	}
	
	x /= total;
	y /= total;
	xx = xx / total - x * x;
	xy = xy / total - x * y;
	yy = yy / total - y * y;
	middle = (xx + yy) * 0.5;
	stretch = hypot((xx - yy) * 0.5, xy);
	return (names_place) {
		.center = { .x = (float)x, .y = (float)y },
		.length = (float)sqrt(middle + stretch),
		.thickness = (float)sqrt(middle - stretch),
		.tilt = (names->piece.count == 1) ? names_longest_tilt(names, map, first) : ((float)atan2(xy * 2.0, xx - yy) * 0.5f),
	};
}

static float names_longest_tilt(NAMES* const names, const MAP* const map, const uint32_t province)
{
	const MAP_Box box = MAP_ProvinceGet(map, province)->box;
	float longest = 0.0f, tilt = 0.0f;
	uint32_t x = 0, y = 0, i = 0, k = 0;
	names->row_ends.count = 0;
	
	for (y = box.top; y < box.bottom; y++) {
		uint32_t first = MAP_NONE, last = MAP_NONE;
		
		for (x = box.left; x < box.right; x++) {
			if (MAP_ProvinceAtPixel(map, x, y) == province) {
				first = (first == MAP_NONE) ? x : first;
				last = x;
			}
		}
		
		if (first != MAP_NONE) {
			MEMORY_PUSH(&names->row_ends, (MATHS_Vec2) { .x = (float)first, .y = (float)y });
			MEMORY_PUSH(&names->row_ends, (MATHS_Vec2) { .x = (float)last, .y = (float)y });
		}
	}
	
	for (i = 0; i < names->row_ends.count; i++) {
		for (k = 0; k < i; k++) {
			const float across = names->row_ends.array[i].x - names->row_ends.array[k].x;
			const float down = names->row_ends.array[i].y - names->row_ends.array[k].y;
			const float length = across * across + down * down;
			
			if (length > longest) {
				longest = length;
				tilt = (across < 0.0f) ? atan2f(-down, -across) : atan2f(down, across);
			}
		}
	}
	
	return tilt;
}

static void names_capitalize(char* const name)
{
	uint8_t previous = 0;
	size_t i = 0;
	
	for (i = 0; name[i] != '\0'; i++) {
		const uint8_t letter = (uint8_t)name[i];
		const bool is_accented = previous == 0xC3u && letter >= 0xA0u && letter <= 0xBEu && letter != 0xB7u;
		
		if (is_accented || (letter >= 'a' && letter <= 'z')) {
			name[i] = (char)(letter - 32u);
		}
		
		previous = letter;
	}
}

static void names_write(NAMES* const names, const names_place place, const char* const name)
{
	const size_t size = strlen(name);
	const float capital = ATLAS_CapitalHeight(names->atlas), width = ATLAS_TextWidth(names->atlas, name, size);
	const float height = fminf(fminf(place.length * NAMES_WIDTH * capital / width, place.thickness * NAMES_HEIGHT), NAMES_HEIGHT_MAXIMUM);
	const float scale = height * settings.names_size / capital;
	const MATHS_Vec2 right = { .x = cosf(place.tilt) * scale, .y = sinf(place.tilt) * scale };
	float pen = width * -0.5f;
	uint32_t previous = 0, i = 0;
	size_t at = 0;
	
	if (height < settings.names_smallest) {
		return;
	}
	
	while (at < size) {
		const uint32_t codepoint = ATLAS_NextCodepoint(name, size, &at);
		const ATLAS_Glyph* const glyph = ATLAS_GlyphGet(names->atlas, codepoint);
		pen += ATLAS_Kerning(names->atlas, previous, codepoint);
		
		for (i = 0; i < GPU_QUAD_SIZE; i++) {
			const float x = pen + glyph->offset.x + glyph->size.x * GPU_QUAD[i].x;
			const float y = capital * 0.5f + glyph->offset.y + glyph->size.y * GPU_QUAD[i].y;
			MEMORY_PUSH(&names->vertices, (GPU_Vertex) {
				.position = { .x = place.center.x + right.x * x - right.y * y, .y = place.center.y + right.y * x + right.x * y },
				.texcoords = {
					.x = MATHS_Lerp(glyph->texcoords_from.x, glyph->texcoords_to.x, GPU_QUAD[i].x),
					.y = MATHS_Lerp(glyph->texcoords_from.y, glyph->texcoords_to.y, GPU_QUAD[i].y),
				},
			});
		}
		
		pen += glyph->advance;
		previous = codepoint;
	}
}

static float names_edge(const float distance)
{
	return 0.5f - distance / (float)NAMES_REACH * 0.5f;
}

