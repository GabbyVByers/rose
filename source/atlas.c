
/*
 *   Source [atlas.c]
 */

#include "atlas.h"
#include "memory.h"
#include "font.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

constexpr static uint32_t ATLAS_GLYPH_COUNT = 256u;
constexpr static uint32_t ATLAS_GLYPH_MISSING = 0u;
constexpr static uint32_t ATLAS_SLOT_WHITE = ATLAS_GLYPH_COUNT;
constexpr static uint32_t ATLAS_SLOT_COUNT = ATLAS_SLOT_WHITE + 1u;
constexpr static uint32_t ATLAS_WHITE_SIZE = 4u;
constexpr static uint32_t ATLAS_GAP = 2u;
constexpr static uint32_t ATLAS_CURVE_STEPS = 5u;
constexpr static uint8_t ATLAS_COVERAGE_INSIDE = 128u;
constexpr static float ATLAS_LENGTH_MINIMUM = 1e-4f;
constexpr static float ATLAS_SAME_DISTANCE = 1e-3f;
constexpr static float ATLAS_CORNER_SHARPNESS = 0.5f;
constexpr static uint32_t ATLAS_WIDTH_MINIMUM = 128u;
constexpr static uint32_t ATLAS_CODEPOINT_INVALID = 0xFFFDu;

typedef struct {
	uint8_t* coverage;
	uint32_t width;
	uint32_t height;
	uint32_t x;
	uint32_t y;
} atlas_bitmap;

typedef struct {
	float* nearest;
	float* distances;
	uint32_t width;
	uint32_t height;
	float reach;
} atlas_field;

typedef struct {
	atlas_bitmap bitmaps[ATLAS_SLOT_COUNT];
	uint32_t order[ATLAS_SLOT_COUNT];
	uint32_t count;
	uint32_t width;
	uint32_t height;
} atlas_sheet;

struct ATLAS {
	font* face;
	float scale;
	float capital_height;
	uint32_t reach;
	uint32_t indices[ATLAS_GLYPH_COUNT];
	ATLAS_Glyph slots[ATLAS_SLOT_COUNT];
	GPU_Texture* texture;
};

static void atlas_check(int, const char*);
static bool atlas_has(uint32_t);
static void atlas_add(ATLAS*, atlas_sheet*, uint32_t, uint32_t, uint32_t, const uint8_t*);
static void atlas_add_glyph(ATLAS*, atlas_sheet*, uint32_t, const char*);
static void atlas_measure(const ATLAS*, uint32_t, font_bitmap*, const char*);
static void atlas_measure_line(const atlas_field*, MATHS_Vec2, MATHS_Vec2);
static int atlas_compare_heights(const void*, const void*);
static void atlas_pack(atlas_sheet*);
static void atlas_print(GPU*, ATLAS*, atlas_sheet*);

/*
 *   API
 */

ATLAS* ATLAS_Create(GPU* const gpu, const ATLAS_Options options)
{
	ATLAS* const atlas = MEMORY_CREATE(ATLAS, 1);
	atlas_sheet* const sheet = MEMORY_CREATE(atlas_sheet, 1);
	uint8_t white[ATLAS_WHITE_SIZE * ATLAS_WHITE_SIZE] = { 0 };
	font_metrics metrics = { .units_per_em = 1 };
	font_glyph_metrics capital = { .advance = 0 };
	uint32_t i = 0;
	atlas_check(font_create(options.font, &atlas->face), options.font);
	font_get_metrics(atlas->face, &metrics);
	atlas->scale = options.size / (float)metrics.units_per_em;
	atlas->reach = options.reach;
	
	for (i = 0; i < ATLAS_GLYPH_COUNT; i++) {
		if (i == ATLAS_GLYPH_MISSING || atlas_has(i)) {
			atlas_add_glyph(atlas, sheet, i, options.font);
		}
	}
	
	font_get_glyph_metrics(atlas->face, atlas->indices['H'], &capital);
	atlas->capital_height = (float)capital.y_max * atlas->scale;
	memset(white, 0xFF, sizeof(white));
	atlas_add(atlas, sheet, ATLAS_SLOT_WHITE, ATLAS_WHITE_SIZE, ATLAS_WHITE_SIZE, white);
	atlas_pack(sheet);
	atlas_print(gpu, atlas, sheet);
	free(sheet);
	return atlas;
}

void ATLAS_Destroy(ATLAS* const atlas)
{
	if (atlas == nullptr) {
		return;
	}
	
	GPU_TextureDestroy(atlas->texture);
	font_destroy(atlas->face);
	free(atlas);
}

const GPU_Texture* ATLAS_Texture(const ATLAS* const atlas)
{
	return atlas->texture;
}

MATHS_Vec2 ATLAS_White(const ATLAS* const atlas)
{
	const ATLAS_Glyph* const white = &atlas->slots[ATLAS_SLOT_WHITE];
	return MATHS_Vec2Lerp(white->texcoords_from, white->texcoords_to, 0.5f);
}

float ATLAS_CapitalHeight(const ATLAS* const atlas)
{
	return atlas->capital_height;
}

const ATLAS_Glyph* ATLAS_GlyphGet(const ATLAS* const atlas, const uint32_t codepoint)
{
	return &atlas->slots[atlas_has(codepoint) ? codepoint : ATLAS_GLYPH_MISSING];
}

float ATLAS_Kerning(const ATLAS* const atlas, const uint32_t left, const uint32_t right)
{
	int32_t kerning = 0;
	
	if (atlas_has(left) && atlas_has(right)) {
		font_get_kerning(atlas->face, atlas->indices[left], atlas->indices[right], &kerning);
	}
	
	return (float)kerning * atlas->scale;
}

uint32_t ATLAS_NextCodepoint(const char* const text, const size_t size, size_t* const at)
{
	const uint8_t lead = (uint8_t)text[*at];
	const size_t extra = (lead >= 0xF0u) ? 3u : (lead >= 0xE0u) ? 2u : (lead >= 0xC0u) ? 1u : 0u;
	uint32_t codepoint = (extra == 0) ? lead : (lead & (0x3Fu >> extra));
	size_t i = 0;
	(*at)++;
	
	if (lead >= 0x80u && extra == 0) {
		return ATLAS_CODEPOINT_INVALID;
	}
	
	for (i = 0; i < extra; i++) {
		if (*at >= size || ((uint8_t)text[*at] & 0xC0u) != 0x80u) {
			return ATLAS_CODEPOINT_INVALID;
		}
		
		codepoint = codepoint << 6 | ((uint8_t)text[*at] & 0x3Fu);
		(*at)++;
	}
	
	return codepoint;
}

float ATLAS_TextWidth(const ATLAS* const atlas, const char* const text, const size_t size)
{
	uint32_t previous = 0;
	float width = 0.0f;
	size_t at = 0;
	
	while (at < size) {
		const uint32_t codepoint = ATLAS_NextCodepoint(text, size, &at);
		width += ATLAS_Kerning(atlas, previous, codepoint) + ATLAS_GlyphGet(atlas, codepoint)->advance;
		previous = codepoint;
	}
	
	return width;
}

/*
 *   Internal
 */

static void atlas_check(const int status, const char* const path)
{
	if (status != FONT_SUCCESS) {
		fprintf(stderr, "%s: %s\n", path, font_error(status));
		exit(EXIT_FAILURE);
	}
}

static bool atlas_has(const uint32_t codepoint)
{
	return (codepoint >= 32u && codepoint <= 126u) || (codepoint >= 160u && codepoint <= 255u);
}

static void atlas_add(ATLAS* const atlas, atlas_sheet* const sheet, const uint32_t slot,
	const uint32_t width, const uint32_t height, const uint8_t* const coverage)
{
	const size_t size = (size_t)width * (size_t)height;
	atlas_bitmap* const bitmap = &sheet->bitmaps[slot];
	atlas->slots[slot].size = (MATHS_Vec2) { .x = (float)width, .y = (float)height };
	
	if (size == 0) {
		return;
	}
	
	bitmap->width = width;
	bitmap->height = height;
	bitmap->coverage = MEMORY_CREATE(uint8_t, size);
	memcpy(bitmap->coverage, coverage, size);
	sheet->order[sheet->count] = slot;
	sheet->count++;
}

static void atlas_add_glyph(ATLAS* const atlas, atlas_sheet* const sheet, const uint32_t codepoint, const char* const path)
{
	ATLAS_Glyph* const glyph = &atlas->slots[codepoint];
	font_bitmap bitmap = { .pixels = nullptr };
	font_glyph_metrics metrics = { .advance = 0 };
	
	if (codepoint != ATLAS_GLYPH_MISSING) {
		font_get_glyph_index(atlas->face, codepoint, &atlas->indices[codepoint]);
	}
	
	atlas_check(font_render_glyph(atlas->face, atlas->indices[codepoint], atlas->scale, &bitmap), path);
	font_get_glyph_metrics(atlas->face, atlas->indices[codepoint], &metrics);
	
	if (atlas->reach > 0 && bitmap.pixels != nullptr) {
		atlas_measure(atlas, atlas->indices[codepoint], &bitmap, path);
	}
	
	glyph->advance = (float)metrics.advance * atlas->scale;
	glyph->offset = (MATHS_Vec2) { .x = (float)bitmap.offset_x, .y = (float)bitmap.offset_y };
	atlas_add(atlas, sheet, codepoint, bitmap.width, bitmap.height, bitmap.pixels);
	font_free_bitmap(&bitmap);
}

static void atlas_measure(const ATLAS* const atlas, const uint32_t glyph, font_bitmap* const bitmap, const char* const path)
{
	const uint32_t reach = atlas->reach, width = bitmap->width + reach * 2u, height = bitmap->height + reach * 2u;
	const size_t count = (size_t)width * (size_t)height;
	const float left = (float)bitmap->offset_x - (float)reach, top = (float)bitmap->offset_y - (float)reach;
	const atlas_field field = {
		.nearest = MEMORY_CREATE(float, count),
		.distances = MEMORY_CREATE(float, count),
		.width = width,
		.height = height,
		.reach = (float)reach,
	};
	uint8_t* const pixels = MEMORY_CREATE(uint8_t, count);
	font_outline outline = { .vertices = nullptr };
	MATHS_Vec2 from = { .x = 0.0f };
	size_t i = 0;
	uint32_t x = 0, y = 0, step = 0;
	atlas_check(font_get_outline(atlas->face, glyph, &outline), path);
	
	for (i = 0; i < count; i++) {
		field.nearest[i] = field.reach * field.reach;
		field.distances[i] = field.reach * field.reach;
	}
	
	for (i = 0; i < outline.count; i++) {
		const font_vertex* const vertex = &outline.vertices[i];
		const MATHS_Vec2 to = { .x = vertex->x * atlas->scale - left, .y = -vertex->y * atlas->scale - top };
		const MATHS_Vec2 control = { .x = vertex->control_x * atlas->scale - left, .y = -vertex->control_y * atlas->scale - top };
		MATHS_Vec2 start = from;
		
		if (vertex->is_line) {
			atlas_measure_line(&field, from, to);
		}
		
		for (step = 1; vertex->is_bezier && step <= ATLAS_CURVE_STEPS; step++) {
			const float t = (float)step / (float)ATLAS_CURVE_STEPS;
			const MATHS_Vec2 end = MATHS_Vec2Lerp(MATHS_Vec2Lerp(from, control, t), MATHS_Vec2Lerp(control, to, t), t);
			atlas_measure_line(&field, start, end);
			start = end;
		}
		
		from = to;
	}
	
	for (y = 0; y < height; y++) {
		for (x = 0; x < width; x++) {
			const uint32_t column = x - reach, row = y - reach;
			const bool is_covered = column < bitmap->width && row < bitmap->height;
			const bool is_inside = is_covered && bitmap->pixels[(size_t)row * (size_t)bitmap->width + (size_t)column] >= ATLAS_COVERAGE_INSIDE;
			const size_t at = (size_t)y * (size_t)width + (size_t)x;
			const float distance = sqrtf(field.distances[at]);
			const float depth = is_inside ? distance : -distance;
			pixels[at] = (uint8_t)((depth / field.reach + 1.0f) * 127.5f + 0.5f);
		}
	}
	
	font_free_outline(&outline);
	font_free_bitmap(bitmap);
	free(field.nearest);
	free(field.distances);
	*bitmap = (font_bitmap) { .pixels = pixels, .width = width, .height = height, .offset_x = (int32_t)left, .offset_y = (int32_t)top };
}

static void atlas_measure_line(const atlas_field* const field, const MATHS_Vec2 from, const MATHS_Vec2 to)
{
	const uint32_t left = (uint32_t)fmaxf(fminf(from.x, to.x) - field->reach, 0.0f);
	const uint32_t top = (uint32_t)fmaxf(fminf(from.y, to.y) - field->reach, 0.0f);
	const uint32_t right = (uint32_t)fminf(fmaxf(from.x, to.x) + field->reach + 1.0f, (float)field->width);
	const uint32_t bottom = (uint32_t)fminf(fmaxf(from.y, to.y) + field->reach + 1.0f, (float)field->height);
	const float length = MATHS_Vec2Distance(from, to);
	const MATHS_Vec2 line = MATHS_Vec2Normalize(MATHS_Vec2Sub(to, from));
	uint32_t x = 0, y = 0;
	
	if (length < ATLAS_LENGTH_MINIMUM) {
		return;
	}
	
	for (y = top; y < bottom; y++) {
		for (x = left; x < right; x++) {
			const size_t at = (size_t)y * (size_t)field->width + (size_t)x;
			const float right_of = (float)x + 0.5f - from.x, below = (float)y + 0.5f - from.y;
			const float along = right_of * line.x + below * line.y, across = right_of * line.y - below * line.x;
			const float past = (along < 0.0f) ? along : (along > length) ? (along - length) : 0.0f;
			const float squared = past * past + across * across;
			
			if (squared < field->nearest[at] - ATLAS_SAME_DISTANCE) {
				field->nearest[at] = squared;
				field->distances[at] = fmaxf(across * across, squared * ATLAS_CORNER_SHARPNESS);
			}
			
			else if (squared < field->nearest[at] + ATLAS_SAME_DISTANCE) {
				field->distances[at] = fmaxf(field->distances[at], across * across);
			}
		}
	}
}

static int atlas_compare_heights(const void* const a, const void* const b)
{
	const uint64_t x = *(const uint64_t*)a, y = *(const uint64_t*)b;
	return (x < y) - (x > y);
}

static void atlas_pack(atlas_sheet* const sheet)
{
	uint64_t keys[ATLAS_SLOT_COUNT] = { 0 };
	uint64_t area = 0;
	uint32_t x = ATLAS_GAP, y = ATLAS_GAP, row_height = 0, i = 0;
	sheet->width = ATLAS_WIDTH_MINIMUM;
	
	for (i = 0; i < sheet->count; i++) {
		const atlas_bitmap* const bitmap = &sheet->bitmaps[sheet->order[i]];
		keys[i] = (uint64_t)bitmap->height << 32 | sheet->order[i];
		area += (uint64_t)(bitmap->width + ATLAS_GAP) * (uint64_t)(bitmap->height + ATLAS_GAP);
		
		while (sheet->width < bitmap->width + ATLAS_GAP * 2u) {
			sheet->width *= 2u;
		}
	}
	
	while ((uint64_t)sheet->width * (uint64_t)sheet->width < area) {
		sheet->width *= 2u;
	}
	
	qsort(keys, sheet->count, sizeof(*keys), atlas_compare_heights);
	
	for (i = 0; i < sheet->count; i++) {
		atlas_bitmap* const bitmap = &sheet->bitmaps[(uint32_t)keys[i]];
		
		if (x + bitmap->width + ATLAS_GAP > sheet->width) {
			x = ATLAS_GAP;
			y += row_height + ATLAS_GAP;
			row_height = 0;
		}
		
		bitmap->x = x;
		bitmap->y = y;
		x += bitmap->width + ATLAS_GAP;
		row_height = (bitmap->height > row_height) ? bitmap->height : row_height;
	}
	
	sheet->height = y + row_height + ATLAS_GAP;
}

static void atlas_print(GPU* const gpu, ATLAS* const atlas, atlas_sheet* const sheet)
{
	uint32_t* const pixels = MEMORY_CREATE(uint32_t, (size_t)sheet->width * (size_t)sheet->height);
	const float width = (float)sheet->width, height = (float)sheet->height;
	uint32_t i = 0, x = 0, y = 0;
	
	for (i = 0; i < sheet->count; i++) {
		const uint32_t slot = sheet->order[i];
		const atlas_bitmap* const bitmap = &sheet->bitmaps[slot];
		atlas->slots[slot].texcoords_from = (MATHS_Vec2) { .x = (float)bitmap->x / width, .y = (float)bitmap->y / height };
		atlas->slots[slot].texcoords_to = (MATHS_Vec2) {
			.x = (float)(bitmap->x + bitmap->width) / width,
			.y = (float)(bitmap->y + bitmap->height) / height,
		};
		
		for (y = 0; y < bitmap->height; y++) {
			for (x = 0; x < bitmap->width; x++) {
				const uint32_t coverage = bitmap->coverage[(size_t)y * (size_t)bitmap->width + (size_t)x];
				pixels[(size_t)(bitmap->y + y) * (size_t)sheet->width + (size_t)(bitmap->x + x)] = coverage << 24 | 0x00FFFFFFu;
			}
		}
		
		free(bitmap->coverage);
	}
	
	atlas->texture = GPU_TextureCreate(gpu, sheet->width, sheet->height, atlas->reach > 0);
	GPU_TextureUpdate(atlas->texture, pixels);
	free(pixels);
}

