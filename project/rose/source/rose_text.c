
/*
 *   Source [rose_text.c]
 */

#include "rose_internal.h"

#include <math.h>
#include <stdarg.h>

static constexpr unsigned ROSE_TEXT_TAB_WIDTH  = 4u;
static constexpr unsigned ROSE_TEXT_BORDER     = 1u;
static constexpr uint32_t ROSE_TEXT_NO_GLYPH   = UINT32_MAX;
static constexpr uint32_t ROSE_TEXT_INVALID    = 0xFFFDu;

static uint32_t rose__next_character(const char**);
static void     rose__text_build(ROSE_Text*, const char*, va_list);

ROSE_Text* ROSE_TextCreate(ROSE_Font* font, const char* format, ...)
{
	ROSE_CHECK_ALIVE(true);
	ROSE_CHECK_FRAME(false);
	
	ROSE_ASSERT(font != nullptr);
	ROSE_ASSERT(format != nullptr);
	
	ROSE_Text* text = malloc(sizeof(ROSE_Text));
	ROSE_ASSERT(text != nullptr);
	
	*text = (ROSE_Text) {
		.font     = font,
		.buffer   = nullptr,
		.capacity = 0u,
		.count    = 0u,
		.width    = 0u,
		.height   = 0u,
	};
	
	font->texts++;
	
	va_list args;
	va_start(args, format);
	rose__text_build(text, format, args);
	va_end(args);
	
	rose__text_count++;
	
	return text;
}

void ROSE_TextDestroy(ROSE_Text* text)
{
	ROSE_CHECK_ALIVE(true);
	
	if (text == nullptr) {
		return;
	}
	
	text->font->texts--;
	
	if (text->buffer != nullptr) {
		SDL_ReleaseGPUBuffer(rose__device, text->buffer);
	}
	
	free(text);
	
	rose__text_count--;
}

void ROSE_TextUpdate(ROSE_Text* text, const char* format, ...)
{
	ROSE_CHECK_ALIVE(true);
	
	ROSE_ASSERT(text != nullptr);
	ROSE_ASSERT(format != nullptr);
	
	va_list args;
	va_start(args, format);
	rose__text_build(text, format, args);
	va_end(args);
}

void ROSE_TextSize(const ROSE_Text* text, unsigned* out_width, unsigned* out_height)
{
	ROSE_CHECK_ALIVE(true);
	
	ROSE_ASSERT(text != nullptr);
	
	if (out_width != nullptr) {
		*out_width = text->width;
	}
	
	if (out_height != nullptr) {
		*out_height = text->height;
	}
}

void ROSE_TextDraw(const ROSE_Text* text, const ROSE_Draw2D draw)
{
	ROSE_CHECK_ALIVE(true);
	ROSE_CHECK_FRAME(true);
	
	ROSE_ASSERT(text != nullptr);
	
	if (text->count == 0) {
		return;
	}
	
	const ROSE_Vec2 position = draw.position;
	const float scale = draw.scale;
	const ROSE_Color color = draw.color;
	const float rotation = draw.rotation;
	const float width = (float)text->width * scale;
	const float height = (float)text->height * scale;
	
	const ROSE_Vec2 pivot = {
		.x = draw.centered ? position.x + (width * 0.5f) : position.x,
		.y = draw.centered ? position.y + (height * 0.5f) : position.y,
	};
	
	const ROSE_DrawUniforms uniforms = {
		.tint     = { color.r, color.g, color.b, color.a },
		.uv_rect  = { 0.0f, 0.0f, 1.0f, 1.0f },
		.offset   = { position.x, position.y },
		.scale    = { scale, scale },
		.pivot    = { pivot.x, pivot.y },
		.rotation = rotation,
	};
	
	ROSE__Draw(text->buffer, text->count, ROSE_TRIANGLES, text->font->atlas.handle, rose__linear_sampler, uniforms);
}

static uint32_t rose__next_character(const char** string)
{
	const uint8_t* bytes = (const uint8_t*)*string;
	const uint8_t lead = bytes[0];
	
	unsigned length;
	uint32_t codepoint;
	uint32_t minimum;
	
	if (lead < 0x80) {
		*string += 1;
		return lead;
	}
	
	if ((lead & 0xE0) == 0xC0) {
		length = 2;
		codepoint = lead & 0x1F;
		minimum = 0x80;
	} else if ((lead & 0xF0) == 0xE0) {
		length = 3;
		codepoint = lead & 0x0F;
		minimum = 0x800;
	} else if ((lead & 0xF8) == 0xF0) {
		length = 4;
		codepoint = lead & 0x07;
		minimum = 0x10000;
	} else {
		*string += 1;
		return ROSE_TEXT_INVALID;
	}
	
	for (unsigned i = 1; i < length; i++) {
		if ((bytes[i] & 0xC0) != 0x80) {
			*string += i;
			return ROSE_TEXT_INVALID;
		}
		
		codepoint = (codepoint << 6) | (bytes[i] & 0x3F);
	}
	
	*string += length;
	
	if (codepoint < minimum || codepoint > 0x10FFFF || (codepoint >= 0xD800 && codepoint <= 0xDFFF)) {
		return ROSE_TEXT_INVALID;
	}
	
	return codepoint;
}

static void rose__text_build(ROSE_Text* text, const char* format, va_list args)
{
	va_list measure;
	va_copy(measure, args);
	const int length = vsnprintf(nullptr, 0, format, measure);
	va_end(measure);
	
	ROSE_ASSERT(length >= 0);
	ROSE_ASSERT((unsigned)length <= UINT32_MAX / sizeof(ROSE_Vertex2D) / ROSE_VERTICES_PER_QUAD);
	
	char* string = malloc((size_t)length + 1);
	ROSE_ASSERT(string != nullptr);
	vsnprintf(string, (size_t)length + 1, format, args);
	
	const size_t max_vertices = (size_t)length * ROSE_VERTICES_PER_QUAD;
	ROSE_Vertex2D* vertices = malloc((max_vertices != 0 ? max_vertices : 1) * sizeof(ROSE_Vertex2D));
	ROSE_ASSERT(vertices != nullptr);
	
	const ROSE_Font* font = text->font;
	const float atlas_width = (float)font->atlas.width;
	const float atlas_height = (float)font->atlas.height;
	
	unsigned count = 0;
	unsigned lines = 1;
	float pen_x = 0.0f;
	float max_x = 0.0f;
	int baseline = font->ascent;
	uint32_t previous = ROSE_TEXT_NO_GLYPH;
	
	for (const char* cursor = string; *cursor != '\0';) {
		const uint32_t codepoint = rose__next_character(&cursor);
		
		if (codepoint == '\n') {
			max_x = fmaxf(max_x, pen_x);
			pen_x = 0.0f;
			baseline += font->line_height;
			lines++;
			previous = ROSE_TEXT_NO_GLYPH;
			continue;
		}
		
		if (codepoint == '\t') {
			pen_x += (float)ROSE_TEXT_TAB_WIDTH * font->glyphs[' '].advance;
			previous = ROSE_TEXT_NO_GLYPH;
			continue;
		}
		
		if (codepoint == '\r') {
			continue;
		}
		
		const ROSE_Glyph* glyph = (codepoint < ROSE_FONT_GLYPH_COUNT) ? &font->glyphs[codepoint] : &font->missing;
		
		if (previous != ROSE_TEXT_NO_GLYPH) {
			int32_t kerning = 0;
			font_get_kerning(font->face, previous, glyph->index, &kerning);
			pen_x += (float)kerning * font->scale;
		}
		
		if (glyph->width != 0) {
			constexpr float border = (float)ROSE_TEXT_BORDER;
			const float x0 = roundf(pen_x) + (float)glyph->xoff - border;
			const float y0 = (float)(baseline + glyph->yoff) - border;
			const float x1 = x0 + (float)glyph->width + (border * 2.0f);
			const float y1 = y0 + (float)glyph->height + (border * 2.0f);
			const float u0 = (float)(glyph->x - ROSE_TEXT_BORDER) / atlas_width;
			const float v0 = (float)(glyph->y - ROSE_TEXT_BORDER) / atlas_height;
			const float u1 = (float)(glyph->x + glyph->width + ROSE_TEXT_BORDER) / atlas_width;
			const float v1 = (float)(glyph->y + glyph->height + ROSE_TEXT_BORDER) / atlas_height;
			
			const ROSE_Vertex2D quad[ROSE_VERTICES_PER_QUAD] = {
				{ .position = { .x = x0, .y = y0 }, .texcoords = { .x = u0, .y = v0 }, .color = ROSE_COLOR_WHITE },
				{ .position = { .x = x1, .y = y0 }, .texcoords = { .x = u1, .y = v0 }, .color = ROSE_COLOR_WHITE },
				{ .position = { .x = x1, .y = y1 }, .texcoords = { .x = u1, .y = v1 }, .color = ROSE_COLOR_WHITE },
				{ .position = { .x = x0, .y = y0 }, .texcoords = { .x = u0, .y = v0 }, .color = ROSE_COLOR_WHITE },
				{ .position = { .x = x1, .y = y1 }, .texcoords = { .x = u1, .y = v1 }, .color = ROSE_COLOR_WHITE },
				{ .position = { .x = x0, .y = y1 }, .texcoords = { .x = u0, .y = v1 }, .color = ROSE_COLOR_WHITE },
			};
			
			memcpy(vertices + count, quad, sizeof(quad));
			count += ROSE_VERTICES_PER_QUAD;
		}
		
		pen_x += glyph->advance;
		previous = glyph->index;
	}
	
	max_x = fmaxf(max_x, pen_x);
	
	if (count > text->capacity) {
		const unsigned capacity = (count > text->capacity * 2) ? count : text->capacity * 2;
		ROSE_ASSERT(capacity <= UINT32_MAX / sizeof(ROSE_Vertex2D));
		
		if (text->buffer != nullptr) {
			SDL_ReleaseGPUBuffer(rose__device, text->buffer);
		}
		
		text->buffer = ROSE__VertexBufferCreate((uint32_t)(capacity * sizeof(ROSE_Vertex2D)));
		text->capacity = capacity;
	}
	
	if (count != 0) {
		ROSE__VertexBufferUpload(text->buffer, vertices, (uint32_t)(count * sizeof(ROSE_Vertex2D)));
	}
	
	text->count = count;
	text->width = (unsigned)ceilf(max_x);
	text->height = (unsigned)(font->ascent + font->descent + (int)(lines - 1) * font->line_height);
	
	free(vertices);
	free(string);
}

