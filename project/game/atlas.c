
/*
 *   Source [atlas.c]
 */

#include "atlas.h"
#include "font.h"
#include <SDL3/SDL.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static constexpr uint32_t ATLAS_GLYPH_COUNT = 256u;
static constexpr uint32_t ATLAS_GLYPH_MISSING = 0u;
static constexpr uint32_t ATLAS_IMAGE_MAXIMUM = 16u;
static constexpr uint32_t ATLAS_SLOT_WHITE = ATLAS_GLYPH_COUNT;
static constexpr uint32_t ATLAS_SLOT_IMAGES = ATLAS_SLOT_WHITE + 1u;
static constexpr uint32_t ATLAS_SLOT_COUNT = ATLAS_SLOT_IMAGES + ATLAS_IMAGE_MAXIMUM;
static constexpr uint32_t ATLAS_WHITE_SIZE = 4u;
static constexpr uint32_t ATLAS_GAP = 2u;
static constexpr uint32_t ATLAS_GAP_SCALED = 8u;
static constexpr uint32_t ATLAS_WIDTH_MINIMUM = 128u;
static constexpr uint32_t ATLAS_CODEPOINT_INVALID = 0xFFFDu;
static constexpr size_t ATLAS_PATH_SIZE = 1024u;

typedef struct {
	uint8_t* coverage;
	uint32_t width;
	uint32_t height;
	uint32_t x;
	uint32_t y;
} atlas_bitmap;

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
	float ascent;
	float descent;
	float capital_height;
	uint32_t indices[ATLAS_GLYPH_COUNT];
	ATLAS_Glyph slots[ATLAS_SLOT_COUNT];
	ENGINE_Texture* texture;
};

static void* atlas_allocated(void*);
static void atlas_check(int, const char*);
static bool atlas_has(uint32_t);
static void atlas_add(ATLAS*, atlas_sheet*, uint32_t, uint32_t, uint32_t, const uint8_t*);
static void atlas_add_glyph(ATLAS*, atlas_sheet*, uint32_t, const char*);
static int atlas_compare_heights(const void*, const void*);
static void atlas_pack(atlas_sheet*, uint32_t, bool);
static void atlas_print(ENGINE*, ATLAS*, atlas_sheet*, bool);

/*
 *   API
 */

ATLAS* ATLAS_Create(ENGINE* const engine, const ATLAS_Options options)
{
	ATLAS* const atlas = (ATLAS*)atlas_allocated(calloc(1, sizeof(*atlas)));
	atlas_sheet* const sheet = (atlas_sheet*)atlas_allocated(calloc(1, sizeof(*sheet)));
	uint8_t white[ATLAS_WHITE_SIZE * ATLAS_WHITE_SIZE] = { 0 };
	char path[ATLAS_PATH_SIZE] = { 0 };
	font_metrics metrics = { .units_per_em = 1 };
	font_glyph_metrics capital = { .advance = 0 };
	uint32_t i = 0;
	assert(options.image_count <= ATLAS_IMAGE_MAXIMUM);
	snprintf(path, sizeof(path), "%s%s", SDL_GetBasePath(), options.font);
	atlas_check(font_create(path, &atlas->face), path);
	font_get_metrics(atlas->face, &metrics);
	atlas->scale = options.size / (float)metrics.units_per_em;
	atlas->ascent = (float)metrics.ascent * atlas->scale;
	atlas->descent = (float)-metrics.descent * atlas->scale;
	
	for (i = 0; i < ATLAS_GLYPH_COUNT; i++) {
		if (i == ATLAS_GLYPH_MISSING || atlas_has(i)) {
			atlas_add_glyph(atlas, sheet, i, path);
		}
	}
	
	font_get_glyph_metrics(atlas->face, atlas->indices['H'], &capital);
	atlas->capital_height = (float)capital.y_max * atlas->scale;
	memset(white, 0xFF, sizeof(white));
	atlas_add(atlas, sheet, ATLAS_SLOT_WHITE, ATLAS_WHITE_SIZE, ATLAS_WHITE_SIZE, white);
	
	for (i = 0; i < options.image_count; i++) {
		const ATLAS_Image image = options.images[i];
		atlas_add(atlas, sheet, ATLAS_SLOT_IMAGES + i, image.width, image.height, image.coverage);
	}
	
	atlas_pack(sheet, options.is_scaled ? ATLAS_GAP_SCALED : ATLAS_GAP, options.is_scaled);
	atlas_print(engine, atlas, sheet, options.is_scaled);
	free(sheet);
	return atlas;
}

void ATLAS_Destroy(ATLAS* const atlas)
{
	if (atlas == nullptr) {
		return;
	}
	
	ENGINE_TextureDestroy(atlas->texture);
	font_destroy(atlas->face);
	free(atlas);
}

const ENGINE_Texture* ATLAS_Texture(const ATLAS* const atlas)
{
	return atlas->texture;
}

ENGINE_Vec2 ATLAS_White(const ATLAS* const atlas)
{
	const ATLAS_Glyph* const white = &atlas->slots[ATLAS_SLOT_WHITE];
	return ENGINE_Vec2Lerp(white->texcoords_from, white->texcoords_to, 0.5f);
}

float ATLAS_Ascent(const ATLAS* const atlas)
{
	return atlas->ascent;
}

float ATLAS_Descent(const ATLAS* const atlas)
{
	return atlas->descent;
}

float ATLAS_CapitalHeight(const ATLAS* const atlas)
{
	return atlas->capital_height;
}

const ATLAS_Glyph* ATLAS_ImageGet(const ATLAS* const atlas, const uint32_t image)
{
	assert(image < ATLAS_IMAGE_MAXIMUM);
	return &atlas->slots[ATLAS_SLOT_IMAGES + image];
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

static void* atlas_allocated(void* const memory)
{
	if (memory == nullptr) {
		fputs("out of memory\n", stderr);
		exit(EXIT_FAILURE);
	}
	
	return memory;
}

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
	atlas->slots[slot].size = (ENGINE_Vec2) { .x = (float)width, .y = (float)height };
	
	if (size == 0) {
		return;
	}
	
	bitmap->width = width;
	bitmap->height = height;
	bitmap->coverage = (uint8_t*)atlas_allocated(malloc(size));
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
	glyph->advance = (float)metrics.advance * atlas->scale;
	glyph->offset = (ENGINE_Vec2) { .x = (float)bitmap.offset_x, .y = (float)bitmap.offset_y };
	atlas_add(atlas, sheet, codepoint, bitmap.width, bitmap.height, bitmap.pixels);
	font_free_bitmap(&bitmap);
}

static int atlas_compare_heights(const void* const a, const void* const b)
{
	const uint64_t x = *(const uint64_t*)a, y = *(const uint64_t*)b;
	return (x < y) - (x > y);
}

static void atlas_pack(atlas_sheet* const sheet, const uint32_t gap, const bool is_square)
{
	uint64_t keys[ATLAS_SLOT_COUNT] = { 0 };
	uint64_t area = 0;
	uint32_t x = gap, y = gap, row_height = 0, i = 0;
	sheet->width = ATLAS_WIDTH_MINIMUM;
	
	for (i = 0; i < sheet->count; i++) {
		const atlas_bitmap* const bitmap = &sheet->bitmaps[sheet->order[i]];
		keys[i] = (uint64_t)bitmap->height << 32 | sheet->order[i];
		area += (uint64_t)(bitmap->width + gap) * (uint64_t)(bitmap->height + gap);
		
		while (sheet->width < bitmap->width + gap * 2u) {
			sheet->width *= 2u;
		}
	}
	
	while ((uint64_t)sheet->width * (uint64_t)sheet->width < area) {
		sheet->width *= 2u;
	}
	
	qsort(keys, sheet->count, sizeof(*keys), atlas_compare_heights);
	
	for (i = 0; i < sheet->count; i++) {
		atlas_bitmap* const bitmap = &sheet->bitmaps[(uint32_t)keys[i]];
		
		if (x + bitmap->width + gap > sheet->width) {
			x = gap;
			y += row_height + gap;
			row_height = 0;
		}
		
		bitmap->x = x;
		bitmap->y = y;
		x += bitmap->width + gap;
		row_height = (bitmap->height > row_height) ? bitmap->height : row_height;
	}
	
	sheet->height = y + row_height + gap;
	
	if (is_square) {
		sheet->width = (sheet->width > sheet->height) ? sheet->width : sheet->height;
		sheet->height = sheet->width;
	}
}

static void atlas_print(ENGINE* const engine, ATLAS* const atlas, atlas_sheet* const sheet, const bool is_scaled)
{
	uint32_t* const pixels = (uint32_t*)atlas_allocated(calloc((size_t)sheet->width * (size_t)sheet->height, sizeof(*pixels)));
	const float width = (float)sheet->width, height = (float)sheet->height;
	uint32_t i = 0, x = 0, y = 0;
	
	for (i = 0; i < sheet->count; i++) {
		const uint32_t slot = sheet->order[i];
		const atlas_bitmap* const bitmap = &sheet->bitmaps[slot];
		atlas->slots[slot].texcoords_from = (ENGINE_Vec2) { .x = (float)bitmap->x / width, .y = (float)bitmap->y / height };
		atlas->slots[slot].texcoords_to = (ENGINE_Vec2) {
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
	
	atlas->texture = ENGINE_TextureCreate(engine, sheet->width, sheet->height, is_scaled);
	ENGINE_TextureUpdate(atlas->texture, pixels);
	free(pixels);
}

