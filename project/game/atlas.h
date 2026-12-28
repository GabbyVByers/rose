
/*
 *   Header [atlas.h]
 */

#ifndef ATLAS_HEADER_GUARD
#define ATLAS_HEADER_GUARD

#include "engine.h"
#include <stddef.h>
#include <stdint.h>

typedef struct ATLAS ATLAS;

typedef struct {
	uint32_t width;
	uint32_t height;
	const uint8_t* coverage;
} ATLAS_Image;

typedef struct {
	const char* font;
	float size;
	bool is_scaled;
	const ATLAS_Image* images;
	uint32_t image_count;
} ATLAS_Options;

typedef struct {
	ENGINE_Vec2 offset;
	ENGINE_Vec2 size;
	ENGINE_Vec2 texcoords_from;
	ENGINE_Vec2 texcoords_to;
	float advance;
} ATLAS_Glyph;

[[nodiscard]] ATLAS*                ATLAS_Create(ENGINE* engine, ATLAS_Options options);
              void                  ATLAS_Destroy(ATLAS* atlas);
[[nodiscard]] const ENGINE_Texture* ATLAS_Texture(const ATLAS* atlas);
[[nodiscard]] ENGINE_Vec2           ATLAS_White(const ATLAS* atlas);
[[nodiscard]] float                 ATLAS_Ascent(const ATLAS* atlas);
[[nodiscard]] float                 ATLAS_Descent(const ATLAS* atlas);
[[nodiscard]] float                 ATLAS_CapitalHeight(const ATLAS* atlas);
[[nodiscard]] const ATLAS_Glyph*    ATLAS_ImageGet(const ATLAS* atlas, uint32_t image);
[[nodiscard]] const ATLAS_Glyph*    ATLAS_GlyphGet(const ATLAS* atlas, uint32_t codepoint);
[[nodiscard]] float                 ATLAS_Kerning(const ATLAS* atlas, uint32_t left, uint32_t right);
[[nodiscard]] uint32_t              ATLAS_NextCodepoint(const char* text, size_t size, size_t* at);
[[nodiscard]] float                 ATLAS_TextWidth(const ATLAS* atlas, const char* text, size_t size);

#endif /* ATLAS_HEADER_GUARD */

