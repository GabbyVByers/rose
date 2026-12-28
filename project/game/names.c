
/*
 *   Source [names.c]
 */

#include "names.h"
#include "atlas.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static constexpr uint32_t NAMES_VERTICES_PER_LETTER = 6u;
static constexpr float NAMES_FONT_SIZE = 72.0f;
static constexpr float NAMES_WIDTH = 2.0f;
static constexpr float NAMES_HEIGHT = 0.9f;
static constexpr float NAMES_HEIGHT_MAXIMUM = 72.0f;
static constexpr float NAMES_ZOOM_MAXIMUM = 2.5f;
static constexpr ROSE_Color NAMES_COLOR = { .r = 0.07f, .g = 0.055f, .b = 0.05f, .a = 0.94f };

typedef struct {
	ROSE_Vec2 center;
	float length;
	float thickness;
	float tilt;
} names_place;

struct NAMES {
	ATLAS* atlas;
	ROSE_Shape* shape;
	struct { ROSE_Vertex2D* array; uint32_t count; uint32_t capacity; } vertices;
	struct { uint32_t* array; bool* has; uint32_t capacity; } found;
};

static void* names_allocated(void*);
static names_place names_find_place(NAMES*, const MAP*, const WORLD*, uint32_t);
static void names_capitalize(char*);
static void names_write(NAMES*, names_place, const char*);

/*
 *   API
 */

NAMES* NAMES_Create(const char* const font)
{
	NAMES* const names = (NAMES*)names_allocated(calloc(1, sizeof(*names)));
	names->atlas = ATLAS_Create((ATLAS_Options) { .font = font, .size = NAMES_FONT_SIZE, .is_scaled = true });
	return names;
}

void NAMES_Destroy(NAMES* const names)
{
	if (names == nullptr) {
		return;
	}
	
	ATLAS_Destroy(names->atlas);
	ROSE_ShapeDestroy(names->shape);
	free(names->vertices.array);
	free(names->found.array);
	free(names->found.has);
	free(names);
}

void NAMES_Draw(NAMES* const names, const MAP* const map, const WORLD* const world)
{
	const uint32_t count = world->provinces.count;
	uint32_t i = 0;
	
	if (count == 0 || MAP_Zoom(map) > NAMES_ZOOM_MAXIMUM) {
		return;
	}
	
	if (count > names->found.capacity) {
		names->found.capacity = count * 2u;
		names->found.array = (uint32_t*)names_allocated(realloc(names->found.array, names->found.capacity * sizeof(uint32_t)));
		names->found.has = (bool*)names_allocated(realloc(names->found.has, names->found.capacity * sizeof(bool)));
	}
	
	memset(names->found.has, 0, count * sizeof(bool));
	names->vertices.count = 0;
	
	for (i = 0; i < count; i++) {
		const uint32_t owner = world->provinces.array[i].owner;
		
		if (owner != WORLD_NONE && !names->found.has[i] && MAP_ProvinceGet(map, i)->area > 0) {
			WORLD_Country country = world->countries.array[owner];
			names_capitalize(country.name);
			names_write(names, names_find_place(names, map, world, i), country.name);
		}
	}
	
	if (names->vertices.count == 0) {
		return;
	}
	
	if (names->shape == nullptr) {
		names->shape = ROSE_ShapeCreate(names->vertices.array, names->vertices.count);
	}
	
	else {
		ROSE_ShapeUpdate(names->shape, names->vertices.array, names->vertices.count);
	}
	
	ROSE_ShapeDraw(names->shape, (ROSE_Draw2D) {
		.position = MAP_ToScreen(map, ROSE_VEC2_ZERO),
		.scale = MAP_Zoom(map),
		.color = NAMES_COLOR,
		.texture = ATLAS_Texture(names->atlas),
		.primitive = ROSE_TRIANGLES,
	});
}

/*
 *   Internal
 */

static void* names_allocated(void* const memory)
{
	if (memory == nullptr) {
		fputs("out of memory\n", stderr);
		exit(EXIT_FAILURE);
	}
	
	return memory;
}

static names_place names_find_place(NAMES* const names, const MAP* const map, const WORLD* const world, const uint32_t first)
{
	double total = 0.0, x = 0.0, y = 0.0, xx = 0.0, xy = 0.0, yy = 0.0, middle = 0.0, stretch = 0.0;
	uint32_t width = 0, height = 0, count = 1, i = 0, k = 0;
	MAP_Size(map, &width, &height);
	names->found.array[0] = first;
	names->found.has[first] = true;
	
	for (i = 0; i < count; i++) {
		const MAP_Province* const province = MAP_ProvinceGet(map, names->found.array[i]);
		const double area = (double)province->area, px = (double)province->center.x, py = (double)province->center.y;
		total += area;
		x += area * px;
		y += area * py;
		xx += area * (px * px + area / 12.0);
		xy += area * px * py;
		yy += area * (py * py + area / 12.0);
		
		for (k = 0; k < province->neighbours.count; k++) {
			const uint32_t neighbour = province->neighbours.array[k];
			const bool is_owned = world->provinces.array[neighbour].owner == world->provinces.array[first].owner;
			const bool is_wrapped = fabsf(MAP_ProvinceGet(map, neighbour)->center.x - province->center.x) > (float)width * 0.5f;
			
			if (is_owned && !is_wrapped && !names->found.has[neighbour]) {
				names->found.array[count] = neighbour;
				names->found.has[neighbour] = true;
				count++;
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
		.tilt = (float)atan2(xy * 2.0, xx - yy) * 0.5f,
	};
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
	static constexpr ROSE_Vec2 corners[NAMES_VERTICES_PER_LETTER] = {
		{ .x = 0.0f, .y = 0.0f }, { .x = 1.0f, .y = 0.0f }, { .x = 1.0f, .y = 1.0f },
		{ .x = 0.0f, .y = 0.0f }, { .x = 1.0f, .y = 1.0f }, { .x = 0.0f, .y = 1.0f },
	};
	const size_t size = strlen(name);
	const float capital = ATLAS_CapitalHeight(names->atlas), width = ATLAS_TextWidth(names->atlas, name, size);
	const float height = fminf(fminf(place.length * NAMES_WIDTH * capital / width, place.thickness * NAMES_HEIGHT), NAMES_HEIGHT_MAXIMUM);
	const ROSE_Vec2 right = { .x = cosf(place.tilt) * height / capital, .y = sinf(place.tilt) * height / capital };
	float pen = width * -0.5f;
	uint32_t previous = 0, i = 0;
	size_t at = 0;
	
	while (names->vertices.count + size * NAMES_VERTICES_PER_LETTER > names->vertices.capacity) {
		names->vertices.capacity = names->vertices.capacity * 2u + 1024u;
		names->vertices.array = (ROSE_Vertex2D*)names_allocated(realloc(names->vertices.array, names->vertices.capacity * sizeof(ROSE_Vertex2D)));
	}
	
	while (at < size) {
		const uint32_t codepoint = ATLAS_NextCodepoint(name, size, &at);
		const ATLAS_Glyph* const glyph = ATLAS_GlyphGet(names->atlas, codepoint);
		pen += ATLAS_Kerning(names->atlas, previous, codepoint);
		
		for (i = 0; i < NAMES_VERTICES_PER_LETTER; i++) {
			const float x = pen + glyph->offset.x + glyph->size.x * corners[i].x;
			const float y = capital * 0.5f + glyph->offset.y + glyph->size.y * corners[i].y;
			names->vertices.array[names->vertices.count] = (ROSE_Vertex2D) {
				.position = { .x = place.center.x + right.x * x - right.y * y, .y = place.center.y + right.y * x + right.x * y },
				.texcoords = {
					.x = ROSE_Lerp(glyph->texcoords_from.x, glyph->texcoords_to.x, corners[i].x),
					.y = ROSE_Lerp(glyph->texcoords_from.y, glyph->texcoords_to.y, corners[i].y),
				},
				.color = ROSE_COLOR_WHITE,
			};
			names->vertices.count++;
		}
		
		pen += glyph->advance;
		previous = codepoint;
	}
}

