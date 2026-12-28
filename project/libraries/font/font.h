
/*
 *   Header [font.h]
 */

#ifndef FONT_HEADER_GUARD
#define FONT_HEADER_GUARD

#include <stddef.h>
#include <stdint.h>

#ifndef FONT_MAXIMUM_SIZE
#define FONT_MAXIMUM_SIZE ((size_t)67108864u)
#endif

#ifndef FONT_BITMAP_MAXIMUM_SIZE
#define FONT_BITMAP_MAXIMUM_SIZE ((size_t)16777216u)
#endif

enum : int {
	FONT_SUCCESS = 0,
	FONT_OUT_OF_MEMORY,
	FONT_INVALID_ARGUMENT,
	FONT_FILE_OPEN_FAILED,
	FONT_FILE_READ_FAILED,
	FONT_FILE_TOO_LARGE,
	FONT_INVALID_FONT,
	FONT_UNSUPPORTED_FONT,
	FONT_MISSING_TABLE,
	FONT_INVALID_TABLE,
	FONT_INVALID_GLYPH,
	FONT_INVALID_GLYPH_DATA,
	FONT_BITMAP_TOO_LARGE,
};

typedef struct font font;

typedef struct {
	int32_t units_per_em;
	int32_t ascent;
	int32_t descent;
	int32_t line_gap;
	uint32_t glyph_count;
} font_metrics;

typedef struct {
	int32_t advance;
	int32_t bearing;
	int32_t x_min;
	int32_t y_min;
	int32_t x_max;
	int32_t y_max;
} font_glyph_metrics;

typedef struct {
	bool move_pen;
	bool is_line;
	bool is_bezier;
	float x;
	float y;
	float control_x;
	float control_y;
} font_vertex;

typedef struct {
	font_vertex* vertices;
	size_t count;
} font_outline;

typedef struct {
	uint8_t* pixels;
	uint32_t width;
	uint32_t height;
	int32_t offset_x;
	int32_t offset_y;
} font_bitmap;

[[nodiscard]] int  font_create(const char* path, font** out_font); // Caller is responsible for destroying the returned font. Do so by passing the returned font to "font_destroy()".
              void font_destroy(font* f);
              void font_get_metrics(const font* f, font_metrics* out_metrics);
              void font_get_glyph_index(const font* f, uint32_t codepoint, uint32_t* out_glyph_index);
              void font_get_glyph_metrics(const font* f, uint32_t glyph_index, font_glyph_metrics* out_glyph_metrics);
              void font_get_kerning(const font* f, uint32_t left_glyph_index, uint32_t right_glyph_index, int32_t* out_kerning);
[[nodiscard]] int  font_get_outline(const font* f, uint32_t glyph_index, font_outline* out_outline); // Caller is responsible for freeing the returned outline. Do so by passing the returned outline to "font_free_outline()".
[[nodiscard]] int  font_render_glyph(const font* f, uint32_t glyph_index, float scale, font_bitmap* out_bitmap); // Caller is responsible for freeing the returned bitmap. Do so by passing the returned bitmap to "font_free_bitmap()".
              void font_free_outline(font_outline* outline);
              void font_free_bitmap(font_bitmap* bitmap);
[[nodiscard]] const char* font_error(int status);

#endif /* FONT_HEADER_GUARD */

