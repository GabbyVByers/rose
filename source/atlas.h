
/*
 *   Header [atlas.h]
 */

#ifndef ATLAS_HEADER_GUARD
#define ATLAS_HEADER_GUARD

#include "gpu.h"
#include <stddef.h>
#include <stdint.h>

typedef struct ATLAS ATLAS;

typedef struct {
	const char* font;
	float size;
	uint32_t reach;
} ATLAS_Options;

typedef struct {
	MATHS_Vec2 offset;
	MATHS_Vec2 size;
	MATHS_Vec2 texcoords_from;
	MATHS_Vec2 texcoords_to;
	float advance;
} ATLAS_Glyph;

[[nodiscard]] ATLAS*             ATLAS_Create(GPU* gpu, ATLAS_Options options);
              void               ATLAS_Destroy(ATLAS* atlas);
[[nodiscard]] const GPU_Texture* ATLAS_Texture(const ATLAS* atlas);
[[nodiscard]] MATHS_Vec2         ATLAS_White(const ATLAS* atlas);
[[nodiscard]] float              ATLAS_CapitalHeight(const ATLAS* atlas);
[[nodiscard]] const ATLAS_Glyph* ATLAS_GlyphGet(const ATLAS* atlas, uint32_t codepoint);
[[nodiscard]] float              ATLAS_Kerning(const ATLAS* atlas, uint32_t left, uint32_t right);
[[nodiscard]] uint32_t           ATLAS_NextCodepoint(const char* text, size_t size, size_t* at);
[[nodiscard]] float              ATLAS_TextWidth(const ATLAS* atlas, const char* text, size_t size);

#endif /* ATLAS_HEADER_GUARD */

