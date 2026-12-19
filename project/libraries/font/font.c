
/*
 *   Source [font.c]
 */

#include "font.h"
#include <float.h>
#include <stdio.h>
#include <stdlib.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

static constexpr uint32_t FONT_READ_CHUNK_SIZE            = 65536u;
static constexpr uint32_t FONT_VERSION_TRUETYPE           = 0x00010000u;
static constexpr uint32_t FONT_VERSION_APPLE              = 0x74727565u;
static constexpr uint32_t FONT_VERSION_OPENTYPE           = 0x4F54544Fu;
static constexpr uint32_t FONT_VERSION_COLLECTION         = 0x74746366u;

static constexpr uint32_t FONT_TABLE_HEAD                 = 0u;
static constexpr uint32_t FONT_TABLE_HHEA                 = 1u;
static constexpr uint32_t FONT_TABLE_MAXP                 = 2u;
static constexpr uint32_t FONT_TABLE_HMTX                 = 3u;
static constexpr uint32_t FONT_TABLE_LOCA                 = 4u;
static constexpr uint32_t FONT_TABLE_GLYF                 = 5u;
static constexpr uint32_t FONT_TABLE_CMAP                 = 6u;
static constexpr uint32_t FONT_TABLE_KERN                 = 7u;
static constexpr uint32_t FONT_TABLE_CFF                  = 8u;
static constexpr uint32_t FONT_TABLE_CFF2                 = 9u;
static constexpr uint32_t FONT_TABLE_COUNT                = 10u;
static constexpr uint32_t FONT_REQUIRED_TABLE_COUNT       = 7u;

static constexpr uint32_t FONT_SEGMENT_MOVE               = 0u;
static constexpr uint32_t FONT_SEGMENT_LINE               = 1u;
static constexpr uint32_t FONT_SEGMENT_CURVE              = 2u;
static constexpr uint32_t FONT_CMAP_NONE                  = 0u;
static constexpr uint32_t FONT_CMAP_MAC_ROMAN             = 1u;
static constexpr uint32_t FONT_CMAP_SYMBOL                = 2u;
static constexpr uint32_t FONT_CMAP_UNICODE_BMP           = 3u;
static constexpr uint32_t FONT_CMAP_UNICODE_FULL          = 4u;

static constexpr uint32_t FONT_POINT_ON_CURVE             = 0x01u;
static constexpr uint32_t FONT_POINT_X_SHORT              = 0x02u;
static constexpr uint32_t FONT_POINT_Y_SHORT              = 0x04u;
static constexpr uint32_t FONT_POINT_REPEAT               = 0x08u;
static constexpr uint32_t FONT_POINT_X_SAME               = 0x10u;
static constexpr uint32_t FONT_POINT_Y_SAME               = 0x20u;

static constexpr uint32_t FONT_COMPONENT_WORDS            = 0x0001u;
static constexpr uint32_t FONT_COMPONENT_XY_VALUES        = 0x0002u;
static constexpr uint32_t FONT_COMPONENT_SCALE            = 0x0008u;
static constexpr uint32_t FONT_COMPONENT_MORE             = 0x0020u;
static constexpr uint32_t FONT_COMPONENT_XY_SCALE         = 0x0040u;
static constexpr uint32_t FONT_COMPONENT_TWO_BY_TWO       = 0x0080u;
static constexpr uint32_t FONT_COMPONENT_SCALED_OFFSET    = 0x0800u;
static constexpr uint32_t FONT_COMPONENT_UNSCALED_OFFSET  = 0x1000u;

static constexpr uint32_t FONT_KERN_HORIZONTAL            = 0x0001u;
static constexpr uint32_t FONT_KERN_DIRECTION_MASK        = 0x0007u;
static constexpr uint32_t FONT_KERN_OVERRIDE              = 0x0008u;
static constexpr uint32_t FONT_KERN_FORMAT_MASK           = 0xFF00u;
static constexpr uint32_t FONT_KERN_APPLE_MASK            = 0xE0FFu;

static constexpr uint32_t FONT_MAXIMUM_DEPTH              = 16u;
static constexpr uint32_t FONT_MAXIMUM_POINTS             = 262144u;
static constexpr uint32_t FONT_MAXIMUM_COMPONENTS         = 65536u;
static constexpr uint32_t FONT_MAXIMUM_CURVE_SEGMENTS     = 256u;
static constexpr double   FONT_MAXIMUM_COORDINATE         = 1000000000.0;
static constexpr double   FONT_CURVE_TOLERANCE            = 0.02;

static constexpr uint32_t font_table_tags[FONT_TABLE_COUNT] = {
	0x68656164u, 0x68686561u,
	0x6D617870u, 0x686D7478u,
	0x6C6F6361u, 0x676C7966u,
	0x636D6170u, 0x6B65726Eu,
	0x43464620u, 0x43464632u,
};

struct font {
	uint8_t* data;
	size_t size;
	uint32_t glyph_count;
	uint32_t hmetric_count;
	int32_t units_per_em;
	int32_t ascent;
	int32_t descent;
	int32_t line_gap;
	int32_t loca_format;
	uint64_t hmtx;
	uint64_t loca;
	uint64_t glyf;
	uint64_t glyf_size;
	uint64_t cmap;
	uint32_t cmap_format;
	uint32_t cmap_kind;
	uint64_t kern;
	uint64_t kern_size;
};

typedef struct {
	float x;
	float y;
	uint32_t flags;
} font_point;

typedef struct {
	font_point* points;
	size_t point_count;
	size_t point_capacity;
	size_t* ends;
	size_t contour_count;
	size_t contour_capacity;
	size_t component_count;
} font_shape;

static FILE*    font_open_file(const char*);
static int      font_read_file(FILE*, uint8_t**, size_t*);
static int      font_parse(font*);
static uint32_t font_cmap_score(const font*, uint64_t, uint64_t, uint64_t, uint64_t*, uint32_t*);
static uint32_t font_map_codepoint(const font*, uint32_t);
static uint32_t font_map_trimmed(const font*, uint32_t);
static uint32_t font_map_segments(const font*, uint32_t);
static uint32_t font_map_groups(const font*, uint32_t, int);
static int32_t  font_kern(const font*, uint32_t, uint32_t);
static int32_t  font_kern_pairs(const font*, uint64_t, uint64_t, uint32_t, int*);
static int      font_glyph_range(const font*, uint32_t, uint64_t*, uint64_t*);
static int      font_shape_reserve(font_shape*, size_t, size_t);
static int      font_load_glyph(const font*, uint32_t, font_shape*, uint32_t);
static int      font_load_simple(const font*, uint64_t, uint64_t, uint32_t, font_shape*);
static int      font_read_coordinates(const font*, uint64_t*, uint64_t, font_point*, uint32_t, uint32_t, uint32_t, int);
static int      font_load_composite(const font*, uint64_t, uint64_t, font_shape*, uint32_t);
static int      font_build_outline(const font_shape*, font_outline*);
static void     font_add_vertex(font_outline*, uint32_t, const font_point*, const font_point*);
static int      font_rasterize(const font_outline*, float, font_bitmap*);
static void     font_include_point(double*, double, double);
static void     font_draw_curve(float*, uint32_t, uint32_t, float, float, float, float, float, float);
static void     font_draw_line(float*, uint32_t, uint32_t, float, float, float, float);
static int      font_has(const font*, uint64_t, uint64_t);
static uint8_t  font_u8(const font*, uint64_t);
static int8_t   font_i8(const font*, uint64_t);
static uint16_t font_u16(const font*, uint64_t);
static int16_t  font_i16(const font*, uint64_t);
static uint32_t font_u32(const font*, uint64_t);
static float    font_f2dot14(const font*, uint64_t);
static int64_t  font_floor(double);
static int64_t  font_ceil(double);

/*
 *   API
 */

int font_create(const char* path, font** out_font)
{
	FILE* file = nullptr;
	font* f = nullptr;
	int status = 0;
	
	if (out_font) {
		*out_font = nullptr;
	}
	
	if (!path || !out_font) {
		return FONT_INVALID_ARGUMENT;
	}
	
	f = (font*)calloc(1, sizeof(*f));
	
	if (!f) {
		return FONT_OUT_OF_MEMORY;
	}
	
	file = font_open_file(path);
	
	if (!file) {
		free(f);
		return FONT_FILE_OPEN_FAILED;
	}
	
	status = font_read_file(file, &f->data, &f->size);
	fclose(file);
	
	if (status == FONT_SUCCESS) {
		status = font_parse(f);
	}
	
	if (status != FONT_SUCCESS) {
		font_destroy(f);
		return status;
	}
	
	*out_font = f;
	return FONT_SUCCESS;
}

void font_destroy(font* f)
{
	if (f) {
		free(f->data);
		free(f);
	}
}

void font_get_metrics(const font* f, font_metrics* out_metrics)
{
	if (out_metrics) {
		out_metrics->units_per_em = f ? f->units_per_em : 0;
		out_metrics->ascent = f ? f->ascent : 0;
		out_metrics->descent = f ? f->descent : 0;
		out_metrics->line_gap = f ? f->line_gap : 0;
		out_metrics->glyph_count = f ? f->glyph_count : 0u;
	}
}

void font_get_glyph_index(const font* f, const uint32_t codepoint, uint32_t* out_glyph_index)
{
	uint32_t glyph_index = 0;
	
	if (f) {
		glyph_index = font_map_codepoint(f, codepoint);
		
		if (glyph_index == 0u && f->cmap_kind == FONT_CMAP_SYMBOL && codepoint <= 0xFFu) {
			glyph_index = font_map_codepoint(f, 0xF000u + codepoint);
		}
	}
	
	if (out_glyph_index) {
		*out_glyph_index = glyph_index;
	}
}

void font_get_glyph_metrics(const font* f, const uint32_t glyph_index, font_glyph_metrics* out_glyph_metrics)
{
	int32_t advance_width = 0;
	int32_t left_side_bearing = 0;
	int32_t x_min = 0;
	int32_t y_min = 0;
	int32_t x_max = 0;
	int32_t y_max = 0;
	uint64_t start = 0;
	uint64_t end = 0;
	
	if (f && glyph_index < f->glyph_count) {
		if (glyph_index < f->hmetric_count) {
			advance_width = font_u16(f, f->hmtx + 4u * (uint64_t)glyph_index);
			left_side_bearing = font_i16(f, f->hmtx + 4u * (uint64_t)glyph_index + 2u);
		}
		
		else {
			advance_width = font_u16(f, f->hmtx + 4u * (uint64_t)(f->hmetric_count - 1u));
			left_side_bearing = font_i16(f, f->hmtx + 4u * (uint64_t)f->hmetric_count + 2u * (uint64_t)(glyph_index - f->hmetric_count));
		}
		
		if (font_glyph_range(f, glyph_index, &start, &end) == FONT_SUCCESS && end - start >= 10u) {
			x_min = font_i16(f, start + 2u);
			y_min = font_i16(f, start + 4u);
			x_max = font_i16(f, start + 6u);
			y_max = font_i16(f, start + 8u);
		}
	}
	
	if (out_glyph_metrics) {
		out_glyph_metrics->advance = advance_width;
		out_glyph_metrics->bearing = left_side_bearing;
		out_glyph_metrics->x_min = x_min;
		out_glyph_metrics->y_min = y_min;
		out_glyph_metrics->x_max = x_max;
		out_glyph_metrics->y_max = y_max;
	}
}

void font_get_kerning(const font* f, const uint32_t left_glyph_index, const uint32_t right_glyph_index, int32_t* out_kerning)
{
	int32_t kerning = 0;
	
	if (f && f->kern_size > 0u && left_glyph_index < f->glyph_count && right_glyph_index < f->glyph_count) {
		kerning = font_kern(f, left_glyph_index, right_glyph_index);
	}
	
	if (out_kerning) {
		*out_kerning = kerning;
	}
}

int font_get_outline(const font* f, const uint32_t glyph_index, font_outline* out_outline)
{
	font_shape shape = {};
	int status = 0;
	
	if (out_outline) {
		out_outline->vertices = nullptr;
		out_outline->count = 0;
	}
	
	if (!f || !out_outline) {
		return FONT_INVALID_ARGUMENT;
	}
	
	if (glyph_index >= f->glyph_count) {
		return FONT_INVALID_GLYPH;
	}
	
	status = font_load_glyph(f, glyph_index, &shape, 0u);
	
	if (status == FONT_SUCCESS) {
		status = font_build_outline(&shape, out_outline);
	}
	
	free(shape.points);
	free(shape.ends);
	return status;
}

int font_render_glyph(const font* f, const uint32_t glyph_index, const float scale, font_bitmap* out_bitmap)
{
	font_outline outline = {};
	int status = 0;
	
	if (out_bitmap) {
		out_bitmap->pixels = nullptr;
		out_bitmap->width = 0;
		out_bitmap->height = 0;
		out_bitmap->offset_x = 0;
		out_bitmap->offset_y = 0;
	}
	
	if (!f || !out_bitmap || !(scale > 0.0f) || scale > FLT_MAX) {
		return FONT_INVALID_ARGUMENT;
	}
	
	status = font_get_outline(f, glyph_index, &outline);
	
	if (status == FONT_SUCCESS) {
		status = font_rasterize(&outline, scale, out_bitmap);
	}
	
	font_free_outline(&outline);
	return status;
}

void font_free_outline(font_outline* outline)
{
	if (outline) {
		free(outline->vertices);
		outline->vertices = nullptr;
		outline->count = 0;
	}
}

void font_free_bitmap(font_bitmap* bitmap)
{
	if (bitmap) {
		free(bitmap->pixels);
		bitmap->pixels = nullptr;
		bitmap->width = 0;
		bitmap->height = 0;
		bitmap->offset_x = 0;
		bitmap->offset_y = 0;
	}
}

const char* font_error(const int status)
{
	switch (status) {
		case (FONT_SUCCESS):            { return "success";                              } break;
		case (FONT_OUT_OF_MEMORY):      { return "out of memory";                        } break;
		case (FONT_INVALID_ARGUMENT):   { return "invalid argument";                     } break;
		case (FONT_FILE_OPEN_FAILED):   { return "failed to open file";                  } break;
		case (FONT_FILE_READ_FAILED):   { return "failed to read file";                  } break;
		case (FONT_FILE_TOO_LARGE):     { return "file is too large";                    } break;
		case (FONT_INVALID_FONT):       { return "file is not a truetype font";          } break;
		case (FONT_UNSUPPORTED_FONT):   { return "font outline format is not supported"; } break;
		case (FONT_MISSING_TABLE):      { return "font is missing a required table";     } break;
		case (FONT_INVALID_TABLE):      { return "font contains an invalid table";       } break;
		case (FONT_INVALID_GLYPH):      { return "glyph index out of range";             } break;
		case (FONT_INVALID_GLYPH_DATA): { return "glyph data is corrupt";                } break;
		case (FONT_BITMAP_TOO_LARGE):   { return "bitmap is too large";                  } break;
		default:                        { return "unknown status code";                  } break;
	}
}

/*
 *   Internal
 */

static FILE* font_open_file(const char* path)
{
	#if defined(_WIN32)
	const int length = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path, -1, nullptr, 0);
	wchar_t* wide_path = nullptr;
	FILE* file = nullptr;
	
	if (length <= 0) {
		return nullptr;
	}
	
	wide_path = (wchar_t*)malloc((size_t)length * sizeof(wchar_t));
	
	if (!wide_path) {
		return nullptr;
	}
	
	if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path, -1, wide_path, length) == length) {
		file = _wfopen(wide_path, L"rb");
	}
	
	free(wide_path);
	return file;
	#else
	return fopen(path, "rb");
	#endif
}

static int font_read_file(FILE* file, uint8_t** out_data, size_t* out_size)
{
	uint64_t limit64 = (uint64_t)(FONT_MAXIMUM_SIZE);
	size_t limit = 0;
	size_t size = 0;
	size_t capacity = 0;
	uint8_t* data = nullptr;
	uint8_t* grown = nullptr;
	uint8_t extra = 0;
	
	#if SIZE_MAX < UINT64_MAX
	if (limit64 > (uint64_t)SIZE_MAX) {
		limit64 = (uint64_t)SIZE_MAX;
	}
	#endif
	
	limit = (size_t)limit64;
	
	for (;;) {
		if (size == capacity) {
			if (capacity >= limit) {
				if (fread(&extra, 1u, 1u, file) == 1u) {
					free(data);
					return FONT_FILE_TOO_LARGE;
				}
				
				break;
			}
			
			capacity = capacity == 0u ? FONT_READ_CHUNK_SIZE : capacity * 2u;
			
			if (capacity > limit || capacity < size) {
				capacity = limit;
			}
			
			grown = (uint8_t*)realloc(data, capacity);
			
			if (!grown) {
				free(data);
				return FONT_OUT_OF_MEMORY;
			}
			
			data = grown;
		}
		
		size += fread(data + size, 1u, capacity - size, file);
		
		if (size < capacity) {
			break;
		}
	}
	
	if (ferror(file)) {
		free(data);
		return FONT_FILE_READ_FAILED;
	}
	
	*out_data = data;
	*out_size = size;
	return FONT_SUCCESS;
}

static int font_parse(font* f)
{
	uint64_t offsets[FONT_TABLE_COUNT] = {};
	uint64_t lengths[FONT_TABLE_COUNT] = {};
	int found[FONT_TABLE_COUNT] = {};
	uint64_t base = 0;
	uint64_t record = 0;
	uint64_t subtable = 0;
	uint64_t head = 0;
	uint64_t hhea = 0;
	uint64_t cmap = 0;
	uint32_t version = 0;
	uint32_t table_count = 0;
	uint32_t record_count = 0;
	uint32_t tag = 0;
	uint32_t format = 0;
	uint32_t score = 0;
	uint32_t i = 0;
	uint32_t j = 0;
	
	if (!font_has(f, 0u, 12u)) {
		return FONT_INVALID_FONT;
	}
	
	version = font_u32(f, 0u);
	
	if (version == FONT_VERSION_COLLECTION) {
		base = font_u32(f, 12u);
		
		if (font_u32(f, 8u) == 0u || !font_has(f, base, 12u)) {
			return FONT_INVALID_FONT;
		}
		
		version = font_u32(f, base);
	}
	
	if (version == FONT_VERSION_OPENTYPE) {
		return FONT_UNSUPPORTED_FONT;
	}
	
	if (version != FONT_VERSION_TRUETYPE && version != FONT_VERSION_APPLE) {
		return FONT_INVALID_FONT;
	}
	
	table_count = font_u16(f, base + 4u);
	
	if (!font_has(f, base + 12u, (uint64_t)table_count * 16u)) {
		return FONT_INVALID_FONT;
	}
	
	for (i = 0; i < table_count; i++) {
		record = base + 12u + (uint64_t)i * 16u;
		tag = font_u32(f, record);
		
		for (j = 0; j < FONT_TABLE_COUNT; j++) {
			if (tag == font_table_tags[j] && !found[j]) {
				found[j] = 1;
				offsets[j] = font_u32(f, record + 8u);
				lengths[j] = font_u32(f, record + 12u);
			}
		}
	}
	
	if ((!found[FONT_TABLE_LOCA] || !found[FONT_TABLE_GLYF]) && (found[FONT_TABLE_CFF] || found[FONT_TABLE_CFF2])) {
		return FONT_UNSUPPORTED_FONT;
	}
	
	for (j = 0; j < FONT_REQUIRED_TABLE_COUNT; j++) {
		if (!found[j]) {
			return FONT_MISSING_TABLE;
		}
		
		if (!font_has(f, offsets[j], lengths[j])) {
			return FONT_INVALID_TABLE;
		}
	}
	
	head = offsets[FONT_TABLE_HEAD];
	hhea = offsets[FONT_TABLE_HHEA];
	cmap = offsets[FONT_TABLE_CMAP];
	
	if (lengths[FONT_TABLE_HEAD] < 54u || lengths[FONT_TABLE_HHEA] < 36u || lengths[FONT_TABLE_MAXP] < 6u || lengths[FONT_TABLE_CMAP] < 4u) {
		return FONT_INVALID_TABLE;
	}
	
	f->units_per_em = font_u16(f, head + 18u);
	f->loca_format = font_i16(f, head + 50u);
	f->glyph_count = font_u16(f, offsets[FONT_TABLE_MAXP] + 4u);
	f->ascent = font_i16(f, hhea + 4u);
	f->descent = font_i16(f, hhea + 6u);
	f->line_gap = font_i16(f, hhea + 8u);
	f->hmetric_count = font_u16(f, hhea + 34u);
	f->hmtx = offsets[FONT_TABLE_HMTX];
	f->loca = offsets[FONT_TABLE_LOCA];
	f->glyf = offsets[FONT_TABLE_GLYF];
	f->glyf_size = lengths[FONT_TABLE_GLYF];
	
	if (f->units_per_em == 0 || f->glyph_count == 0u || f->hmetric_count == 0u || (f->loca_format != 0 && f->loca_format != 1)) {
		return FONT_INVALID_TABLE;
	}
	
	if (f->hmetric_count > f->glyph_count) {
		f->hmetric_count = f->glyph_count;
	}
	
	if ((uint64_t)f->hmetric_count * 4u + (uint64_t)(f->glyph_count - f->hmetric_count) * 2u > lengths[FONT_TABLE_HMTX]) {
		return FONT_INVALID_TABLE;
	}
	
	if (((uint64_t)f->glyph_count + 1u) * (f->loca_format == 0 ? 2u : 4u) > lengths[FONT_TABLE_LOCA]) {
		return FONT_INVALID_TABLE;
	}
	
	record_count = font_u16(f, cmap + 2u);
	
	if (4u + (uint64_t)record_count * 8u > lengths[FONT_TABLE_CMAP]) {
		return FONT_INVALID_TABLE;
	}
	
	for (i = 0; i < record_count; i++) {
		score = font_cmap_score(f, cmap, lengths[FONT_TABLE_CMAP], cmap + 4u + (uint64_t)i * 8u, &subtable, &format);
		
		if (score > f->cmap_kind) {
			f->cmap = subtable;
			f->cmap_format = format;
			f->cmap_kind = score;
		}
	}
	
	if (found[FONT_TABLE_KERN] && font_has(f, offsets[FONT_TABLE_KERN], lengths[FONT_TABLE_KERN])) {
		f->kern = offsets[FONT_TABLE_KERN];
		f->kern_size = lengths[FONT_TABLE_KERN];
	}
	
	return FONT_SUCCESS;
}

static uint32_t font_cmap_score(const font* f, const uint64_t cmap, const uint64_t length, const uint64_t record, uint64_t* out_subtable, uint32_t* out_format)
{
	const uint32_t platform = font_u16(f, record);
	const uint32_t encoding = font_u16(f, record + 2u);
	const uint64_t offset = font_u32(f, record + 4u);
	const uint64_t subtable = cmap + offset;
	uint64_t required = 0;
	uint32_t format = 0;
	uint32_t score = FONT_CMAP_NONE;
	
	if (offset > length || length - offset < 4u) {
		return FONT_CMAP_NONE;
	}
	
	format = font_u16(f, subtable);
	
	switch (format) {
		case (0):  { required = 262u;                                              } break;
		case (4):  { required = 16u + 4u * (uint64_t)font_u16(f, subtable + 6u);   } break;
		case (6):  { required = 10u + 2u * (uint64_t)font_u16(f, subtable + 8u);   } break;
		case (12):
		case (13): { required = 16u + 12u * (uint64_t)font_u32(f, subtable + 12u); } break;
		default: break;
	}
	
	if (platform == 0u || (platform == 3u && (encoding == 1u || encoding == 10u))) {
		score = (format == 12u || format == 13u) ? FONT_CMAP_UNICODE_FULL : FONT_CMAP_UNICODE_BMP;
	}
	
	else if (platform == 3u && encoding == 0u) {
		score = FONT_CMAP_SYMBOL;
	}
	
	else if (platform == 1u && encoding == 0u) {
		score = FONT_CMAP_MAC_ROMAN;
	}
	
	if (required == 0u || required > length - offset) {
		return FONT_CMAP_NONE;
	}
	
	*out_subtable = subtable;
	*out_format = format;
	return score;
}

static uint32_t font_map_codepoint(const font* f, const uint32_t codepoint)
{
	uint32_t glyph = 0;
	
	if (f->cmap_kind == FONT_CMAP_NONE || (f->cmap_kind == FONT_CMAP_MAC_ROMAN && codepoint >= 128u)) {
		return 0u;
	}
	
	switch (f->cmap_format) {
		case (0):  { glyph = codepoint < 256u ? font_u8(f, f->cmap + 6u + codepoint) : 0u; } break;
		case (4):  { glyph = font_map_segments(f, codepoint);                              } break;
		case (6):  { glyph = font_map_trimmed(f, codepoint);                               } break;
		case (12): { glyph = font_map_groups(f, codepoint, 0);                             } break;
		case (13): { glyph = font_map_groups(f, codepoint, 1);                             } break;
		default: break;
	}
	
	return glyph < f->glyph_count ? glyph : 0u;
}

static uint32_t font_map_trimmed(const font* f, const uint32_t codepoint)
{
	const uint32_t first = font_u16(f, f->cmap + 6u);
	const uint32_t count = font_u16(f, f->cmap + 8u);
	
	if (codepoint < first || codepoint - first >= count) {
		return 0u;
	}
	
	return font_u16(f, f->cmap + 10u + 2u * (uint64_t)(codepoint - first));
}

static uint32_t font_map_segments(const font* f, const uint32_t codepoint)
{
	const uint32_t segment_count = font_u16(f, f->cmap + 6u) / 2u;
	const uint64_t ends = f->cmap + 14u;
	const uint64_t starts = ends + 2u * (uint64_t)segment_count + 2u;
	const uint64_t deltas = starts + 2u * (uint64_t)segment_count;
	const uint64_t ranges = deltas + 2u * (uint64_t)segment_count;
	uint32_t low = 0;
	uint32_t high = segment_count;
	uint32_t middle = 0;
	uint32_t start = 0;
	uint32_t delta = 0;
	uint32_t range = 0;
	uint32_t glyph = 0;
	
	if (codepoint > 0xFFFFu) {
		return 0u;
	}
	
	while (low < high) {
		middle = low + (high - low) / 2u;
		
		if (font_u16(f, ends + 2u * (uint64_t)middle) < codepoint) {
			low = middle + 1u;
		}
		
		else {
			high = middle;
		}
	}
	
	if (low >= segment_count) {
		return 0u;
	}
	
	start = font_u16(f, starts + 2u * (uint64_t)low);
	delta = font_u16(f, deltas + 2u * (uint64_t)low);
	range = font_u16(f, ranges + 2u * (uint64_t)low);
	
	if (codepoint < start) {
		return 0u;
	}
	
	if (range == 0u) {
		return (codepoint + delta) & 0xFFFFu;
	}
	
	glyph = font_u16(f, ranges + 2u * (uint64_t)low + range + 2u * (uint64_t)(codepoint - start));
	
	if (glyph == 0u) {
		return 0u;
	}
	
	return (glyph + delta) & 0xFFFFu;
}

static uint32_t font_map_groups(const font* f, const uint32_t codepoint, const int many_to_one)
{
	uint32_t low = 0;
	uint32_t high = font_u32(f, f->cmap + 12u);
	uint32_t middle = 0;
	uint64_t group = 0;
	
	while (low < high) {
		middle = low + (high - low) / 2u;
		group = f->cmap + 16u + 12u * (uint64_t)middle;
		
		if (codepoint < font_u32(f, group)) {
			high = middle;
		}
		
		else if (codepoint > font_u32(f, group + 4u)) {
			low = middle + 1u;
		}
		
		else {
			return font_u32(f, group + 8u) + (many_to_one ? 0u : codepoint - font_u32(f, group));
		}
	}
	
	return 0u;
}

static int32_t font_kern(const font* f, const uint32_t left_glyph, const uint32_t right_glyph)
{
	const uint64_t end = f->kern + f->kern_size;
	const uint32_t key = (left_glyph << 16) | right_glyph;
	uint64_t p = f->kern;
	uint64_t length = 0;
	uint32_t count = 0;
	uint32_t coverage = 0;
	uint32_t i = 0;
	int32_t total = 0;
	int found = 0;
	
	if (font_u16(f, p) == 0u) {
		int32_t value = 0;
		count = font_u16(f, p + 2u);
		p += 4u;
		
		for (i = 0; i < count && p + 6u <= end; i++) {
			length = font_u16(f, p + 2u);
			coverage = font_u16(f, p + 4u);
			
			if ((coverage & FONT_KERN_FORMAT_MASK) == 0u && (coverage & FONT_KERN_DIRECTION_MASK) == FONT_KERN_HORIZONTAL) {
				value = font_kern_pairs(f, p + 6u, end, key, &found);
				
				if (found) {
					total = (coverage & FONT_KERN_OVERRIDE) ? value : total + value;
				}
			}
			
			if (length < 6u) {
				break;
			}
			
			p += length;
		}
	}
	
	else if (font_u32(f, p) == 0x00010000u) {
		count = font_u32(f, p + 4u);
		p += 8u;
		
		for (i = 0; i < count && p + 8u <= end; i++) {
			length = font_u32(f, p);
			coverage = font_u16(f, p + 4u);
			
			if ((coverage & FONT_KERN_APPLE_MASK) == 0u) {
				total += font_kern_pairs(f, p + 8u, end, key, &found);
			}
			
			if (length < 8u) {
				break;
			}
			
			p += length;
		}
	}
	
	return total;
}

static int32_t font_kern_pairs(const font* f, const uint64_t p, const uint64_t end, const uint32_t key, int* found)
{
	const uint64_t pairs = p + 8u;
	uint64_t pair = 0;
	uint32_t low = 0;
	uint32_t high = font_u16(f, p);
	uint32_t middle = 0;
	uint32_t pair_key = 0;
	*found = 0;
	
	if (pairs > end) {
		return 0;
	}
	
	if ((uint64_t)high * 6u > end - pairs) {
		high = (uint32_t)((end - pairs) / 6u);
	}
	
	while (low < high) {
		middle = low + (high - low) / 2u;
		pair = pairs + 6u * (uint64_t)middle;
		pair_key = font_u32(f, pair);
		
		if (pair_key < key) {
			low = middle + 1u;
		}
		
		else if (pair_key > key) {
			high = middle;
		}
		
		else {
			*found = 1;
			return font_i16(f, pair + 4u);
		}
	}
	
	return 0;
}

static int font_glyph_range(const font* f, const uint32_t glyph, uint64_t* out_start, uint64_t* out_end)
{
	uint64_t start = 0;
	uint64_t end = 0;
	
	if (glyph >= f->glyph_count) {
		return FONT_INVALID_GLYPH;
	}
	
	if (f->loca_format == 0) {
		start = 2u * (uint64_t)font_u16(f, f->loca + 2u * (uint64_t)glyph);
		end = 2u * (uint64_t)font_u16(f, f->loca + 2u * (uint64_t)glyph + 2u);
	}
	
	else {
		start = font_u32(f, f->loca + 4u * (uint64_t)glyph);
		end = font_u32(f, f->loca + 4u * (uint64_t)glyph + 4u);
	}
	
	if (start > end || end > f->glyf_size) {
		return FONT_INVALID_GLYPH_DATA;
	}
	
	*out_start = f->glyf + start;
	*out_end = f->glyf + end;
	return FONT_SUCCESS;
}

static int font_shape_reserve(font_shape* shape, const size_t points, const size_t contours)
{
	size_t capacity = 0;
	
	if (points > FONT_MAXIMUM_POINTS - shape->point_count || contours > FONT_MAXIMUM_POINTS - shape->contour_count) {
		return FONT_INVALID_GLYPH_DATA;
	}
	
	if (shape->point_count + points > shape->point_capacity) {
		font_point* grown_points = nullptr;
		capacity = shape->point_capacity * 2u;
		
		if (capacity < shape->point_count + points) {
			capacity = shape->point_count + points;
		}
		
		grown_points = (font_point*)realloc(shape->points, capacity * sizeof(font_point));
		
		if (!grown_points) {
			return FONT_OUT_OF_MEMORY;
		}
		
		shape->points = grown_points;
		shape->point_capacity = capacity;
	}
	
	if (shape->contour_count + contours > shape->contour_capacity) {
		size_t* grown_ends = nullptr;
		capacity = shape->contour_capacity * 2u;
		
		if (capacity < shape->contour_count + contours) {
			capacity = shape->contour_count + contours;
		}
		
		grown_ends = (size_t*)realloc(shape->ends, capacity * sizeof(size_t));
		
		if (!grown_ends) {
			return FONT_OUT_OF_MEMORY;
		}
		
		shape->ends = grown_ends;
		shape->contour_capacity = capacity;
	}
	
	return FONT_SUCCESS;
}

static int font_load_glyph(const font* f, const uint32_t glyph, font_shape* shape, const uint32_t depth)
{
	uint64_t start = 0;
	uint64_t end = 0;
	int32_t contours = 0;
	int status = 0;
	status = font_glyph_range(f, glyph, &start, &end);
	
	if (status != FONT_SUCCESS || start == end) {
		return status;
	}
	
	if (end - start < 10u) {
		return FONT_INVALID_GLYPH_DATA;
	}
	
	contours = font_i16(f, start);
	
	if (contours > 0) {
		return font_load_simple(f, start, end, (uint32_t)contours, shape);
	}
	
	if (contours < 0) {
		return font_load_composite(f, start, end, shape, depth);
	}
	
	return FONT_SUCCESS;
}

static int font_load_simple(const font* f, const uint64_t start, const uint64_t end, const uint32_t contour_count, font_shape* shape)
{
	const size_t base = shape->point_count;
	font_point* points = nullptr;
	uint64_t p = start + 10u;
	uint32_t point_count = 0;
	uint32_t previous = 0;
	uint32_t last = 0;
	uint32_t flags = 0;
	uint32_t repeat = 0;
	uint32_t i = 0;
	int status = 0;
	
	if ((uint64_t)contour_count * 2u + 2u > end - p) {
		return FONT_INVALID_GLYPH_DATA;
	}
	
	point_count = (uint32_t)font_u16(f, p + 2u * (uint64_t)(contour_count - 1u)) + 1u;
	status = font_shape_reserve(shape, point_count, contour_count);
	
	if (status != FONT_SUCCESS) {
		return status;
	}
	
	for (i = 0; i < contour_count; i++) {
		last = font_u16(f, p + 2u * (uint64_t)i);
		
		if (last < previous) {
			return FONT_INVALID_GLYPH_DATA;
		}
		
		shape->ends[shape->contour_count + i] = base + last;
		previous = last;
	}
	
	p += 2u * (uint64_t)contour_count;
	p += 2u + (uint64_t)font_u16(f, p);
	
	if (p > end) {
		return FONT_INVALID_GLYPH_DATA;
	}
	
	points = shape->points + base;
	i = 0;
	
	while (i < point_count) {
		if (p >= end) {
			return FONT_INVALID_GLYPH_DATA;
		}
		
		flags = font_u8(f, p);
		repeat = 0;
		p += 1u;
		
		if (flags & FONT_POINT_REPEAT) {
			if (p >= end) {
				return FONT_INVALID_GLYPH_DATA;
			}
			
			repeat = font_u8(f, p);
			p += 1u;
		}
		
		if (repeat >= point_count - i) {
			return FONT_INVALID_GLYPH_DATA;
		}
		
		points[i].flags = flags;
		i++;
		
		while (repeat > 0u) {
			points[i].flags = flags;
			repeat--;
			i++;
		}
	}
	
	status = font_read_coordinates(f, &p, end, points, point_count, FONT_POINT_X_SHORT, FONT_POINT_X_SAME, 0);
	
	if (status == FONT_SUCCESS) {
		status = font_read_coordinates(f, &p, end, points, point_count, FONT_POINT_Y_SHORT, FONT_POINT_Y_SAME, 1);
	}
	
	if (status == FONT_SUCCESS) {
		shape->point_count += point_count;
		shape->contour_count += contour_count;
	}
	
	return status;
}

static int font_read_coordinates(const font* f, uint64_t* position, const uint64_t end, font_point* points, const uint32_t count, const uint32_t short_flag, const uint32_t same_flag, const int vertical)
{
	uint64_t p = *position;
	int64_t value = 0;
	uint32_t flags = 0;
	uint32_t i = 0;
	
	for (i = 0; i < count; i++) {
		flags = points[i].flags;
		
		if (flags & short_flag) {
			if (p >= end) {
				return FONT_INVALID_GLYPH_DATA;
			}
			
			value += (flags & same_flag) ? (int64_t)font_u8(f, p) : -(int64_t)font_u8(f, p);
			p += 1u;
		}
		
		else if (!(flags & same_flag)) {
			if (end - p < 2u) {
				return FONT_INVALID_GLYPH_DATA;
			}
			
			value += font_i16(f, p);
			p += 2u;
		}
		
		if (vertical) {
			points[i].y = (float)value;
		}
		
		else {
			points[i].x = (float)value;
		}
	}
	
	*position = p;
	return FONT_SUCCESS;
}

static int font_load_composite(const font* f, const uint64_t start, const uint64_t end, font_shape* shape, const uint32_t depth)
{
	const size_t base = shape->point_count;
	size_t first = 0;
	size_t i = 0;
	uint64_t p = start + 10u;
	uint64_t transform = 0;
	uint32_t flags = 0;
	uint32_t glyph = 0;
	uint32_t size = 0;
	int32_t argument1 = 0;
	int32_t argument2 = 0;
	float a = 1.0f;
	float b = 0.0f;
	float c = 0.0f;
	float d = 1.0f;
	float dx = 0.0f;
	float dy = 0.0f;
	float x = 0.0f;
	float y = 0.0f;
	int status = 0;
	
	if (depth >= FONT_MAXIMUM_DEPTH) {
		return FONT_INVALID_GLYPH_DATA;
	}
	
	do {
		flags = font_u16(f, p);
		glyph = font_u16(f, p + 2u);
		transform = p + ((flags & FONT_COMPONENT_WORDS) ? 8u : 6u);
		size = (flags & FONT_COMPONENT_WORDS) ? 8u : 6u;
		
		if (flags & FONT_COMPONENT_SCALE) {
			size += 2u;
		}
		
		else if (flags & FONT_COMPONENT_XY_SCALE) {
			size += 4u;
		}
		
		else if (flags & FONT_COMPONENT_TWO_BY_TWO) {
			size += 8u;
		}
		
		if (end - p < size || shape->component_count >= FONT_MAXIMUM_COMPONENTS) {
			return FONT_INVALID_GLYPH_DATA;
		}
		
		shape->component_count++;
		
		if (flags & FONT_COMPONENT_WORDS) {
			argument1 = (flags & FONT_COMPONENT_XY_VALUES) ? font_i16(f, p + 4u) : (int32_t)font_u16(f, p + 4u);
			argument2 = (flags & FONT_COMPONENT_XY_VALUES) ? font_i16(f, p + 6u) : (int32_t)font_u16(f, p + 6u);
		}
		
		else {
			argument1 = (flags & FONT_COMPONENT_XY_VALUES) ? font_i8(f, p + 4u) : (int32_t)font_u8(f, p + 4u);
			argument2 = (flags & FONT_COMPONENT_XY_VALUES) ? font_i8(f, p + 5u) : (int32_t)font_u8(f, p + 5u);
		}
		
		a = 1.0f; b = 0.0f; c = 0.0f; d = 1.0f;
		
		if (flags & FONT_COMPONENT_SCALE) {
			a = font_f2dot14(f, transform);
			d = a;
		}
		
		else if (flags & FONT_COMPONENT_XY_SCALE) {
			a = font_f2dot14(f, transform);
			d = font_f2dot14(f, transform + 2u);
		}
		
		else if (flags & FONT_COMPONENT_TWO_BY_TWO) {
			a = font_f2dot14(f, transform);
			b = font_f2dot14(f, transform + 2u);
			c = font_f2dot14(f, transform + 4u);
			d = font_f2dot14(f, transform + 6u);
		}
		
		first = shape->point_count;
		status = font_load_glyph(f, glyph, shape, depth + 1u);
		
		if (status != FONT_SUCCESS) {
			return status == FONT_INVALID_GLYPH ? FONT_INVALID_GLYPH_DATA : status;
		}
		
		for (i = first; i < shape->point_count; i++) {
			x = shape->points[i].x;
			y = shape->points[i].y;
			shape->points[i].x = a * x + c * y;
			shape->points[i].y = b * x + d * y;
		}
		
		if (flags & FONT_COMPONENT_XY_VALUES) {
			dx = (float)argument1;
			dy = (float)argument2;
			
			if ((flags & FONT_COMPONENT_SCALED_OFFSET) && !(flags & FONT_COMPONENT_UNSCALED_OFFSET)) {
				dx = a * (float)argument1 + c * (float)argument2;
				dy = b * (float)argument1 + d * (float)argument2;
			}
		}
		
		else {
			if ((size_t)argument1 >= first - base || (size_t)argument2 >= shape->point_count - first) {
				return FONT_INVALID_GLYPH_DATA;
			}
			
			dx = shape->points[base + (size_t)argument1].x - shape->points[first + (size_t)argument2].x;
			dy = shape->points[base + (size_t)argument1].y - shape->points[first + (size_t)argument2].y;
		}
		
		for (i = first; i < shape->point_count; i++) {
			shape->points[i].x += dx;
			shape->points[i].y += dy;
		}
		
		p += size;
	} while (flags & FONT_COMPONENT_MORE);
	
	return FONT_SUCCESS;
}

static int font_build_outline(const font_shape* shape, font_outline* outline)
{
	const font_point* points = shape->points;
	const font_point* point = nullptr;
	font_point begin = {};
	font_point middle = {};
	font_point pending = {};
	size_t contour = 0;
	size_t first = 0;
	size_t last = 0;
	size_t count = 0;
	size_t start = 0;
	size_t offset = 0;
	size_t k = 0;
	int has_pending = 0;
	
	if (shape->point_count == 0u) {
		return FONT_SUCCESS;
	}
	
	outline->vertices = (font_vertex*)malloc((shape->point_count + 2u * shape->contour_count) * sizeof(font_vertex));
	
	if (!outline->vertices) {
		return FONT_OUT_OF_MEMORY;
	}
	
	for (contour = 0; contour < shape->contour_count; contour++) {
		last = shape->ends[contour];
		
		if (last < first) {
			continue;
		}
		
		count = last - first + 1u;
		start = 0;
		
		while (start < count && !(points[first + start].flags & FONT_POINT_ON_CURVE)) {
			start++;
		}
		
		if (start < count) {
			begin = points[first + start];
			offset = start + 1u;
		}
		
		else {
			begin.x = 0.5f * (points[first].x + points[last].x);
			begin.y = 0.5f * (points[first].y + points[last].y);
			offset = 0;
		}
		
		font_add_vertex(outline, FONT_SEGMENT_MOVE, &begin, nullptr);
		has_pending = 0;
		
		for (k = 0; k < count; k++) {
			point = &points[first + (offset + k) % count];
			
			if (point->flags & FONT_POINT_ON_CURVE) {
				font_add_vertex(outline, has_pending ? FONT_SEGMENT_CURVE : FONT_SEGMENT_LINE, point, has_pending ? &pending : nullptr);
				has_pending = 0;
			}
			
			else {
				if (has_pending) {
					middle.x = 0.5f * (pending.x + point->x);
					middle.y = 0.5f * (pending.y + point->y);
					font_add_vertex(outline, FONT_SEGMENT_CURVE, &middle, &pending);
				}
				
				pending = *point;
				has_pending = 1;
			}
		}
		
		if (has_pending) {
			font_add_vertex(outline, FONT_SEGMENT_CURVE, &begin, &pending);
		}
		
		first = last + 1u;
	}
	
	return FONT_SUCCESS;
}

static void font_add_vertex(font_outline* outline, const uint32_t segment, const font_point* to, const font_point* control)
{
	font_vertex* vertex = &outline->vertices[outline->count];
	vertex->move_pen = segment == FONT_SEGMENT_MOVE;
	vertex->is_line = segment == FONT_SEGMENT_LINE;
	vertex->is_bezier = segment == FONT_SEGMENT_CURVE;
	vertex->x = to->x;
	vertex->y = to->y;
	vertex->control_x = control ? control->x : 0.0f;
	vertex->control_y = control ? control->y : 0.0f;
	outline->count++;
}

static int font_rasterize(const font_outline* outline, const float scale, font_bitmap* bitmap)
{
	const font_vertex* vertex = nullptr;
	double bounds[4] = {};
	int64_t left = 0;
	int64_t top = 0;
	uint64_t width = 0;
	uint64_t height = 0;
	uint64_t stride = 0;
	uint64_t row = 0;
	uint64_t column = 0;
	float* coverage = nullptr;
	const float* line = nullptr;
	uint8_t* pixels = nullptr;
	float x0 = 0.0f;
	float y0 = 0.0f;
	float x1 = 0.0f;
	float y1 = 0.0f;
	float control_x = 0.0f;
	float control_y = 0.0f;
	float sum = 0.0f;
	float value = 0.0f;
	size_t i = 0;
	
	if (outline->count == 0u) {
		return FONT_SUCCESS;
	}
	
	bounds[0] = (double)outline->vertices[0].x * (double)scale; bounds[2] = bounds[0];
	bounds[1] = -(double)outline->vertices[0].y * (double)scale; bounds[3] = bounds[1];
	
	for (i = 0; i < outline->count; i++) {
		vertex = &outline->vertices[i];
		font_include_point(bounds, (double)vertex->x * (double)scale, -(double)vertex->y * (double)scale);
		
		if (vertex->is_bezier) {
			font_include_point(bounds, (double)vertex->control_x * (double)scale, -(double)vertex->control_y * (double)scale);
		}
	}
	
	if (bounds[0] < -FONT_MAXIMUM_COORDINATE || bounds[1] < -FONT_MAXIMUM_COORDINATE || bounds[2] > FONT_MAXIMUM_COORDINATE || bounds[3] > FONT_MAXIMUM_COORDINATE) {
		return FONT_BITMAP_TOO_LARGE;
	}
	
	left = font_floor(bounds[0]);
	top = font_floor(bounds[1]);
	width = (uint64_t)(font_ceil(bounds[2]) - left);
	height = (uint64_t)(font_ceil(bounds[3]) - top);
	stride = width + 2u;
	
	if (width == 0u || height == 0u) {
		return FONT_SUCCESS;
	}
	
	if (width * height > (uint64_t)(FONT_BITMAP_MAXIMUM_SIZE) || stride * height > (uint64_t)SIZE_MAX / sizeof(float)) {
		return FONT_BITMAP_TOO_LARGE;
	}
	
	pixels = (uint8_t*)malloc((size_t)(width * height));
	coverage = (float*)calloc((size_t)(stride * height), sizeof(float));
	
	if (!pixels || !coverage) {
		free(pixels);
		free(coverage);
		return FONT_OUT_OF_MEMORY;
	}
	
	for (i = 0; i < outline->count; i++) {
		vertex = &outline->vertices[i];
		x1 = (float)((double)vertex->x * (double)scale - (double)left);
		y1 = (float)(-(double)vertex->y * (double)scale - (double)top);
		
		if (vertex->is_line) {
			font_draw_line(coverage, (uint32_t)width, (uint32_t)height, x0, y0, x1, y1);
		}
		
		else if (vertex->is_bezier) {
			control_x = (float)((double)vertex->control_x * (double)scale - (double)left);
			control_y = (float)(-(double)vertex->control_y * (double)scale - (double)top);
			font_draw_curve(coverage, (uint32_t)width, (uint32_t)height, x0, y0, control_x, control_y, x1, y1);
		}
		
		x0 = x1;
		y0 = y1;
	}
	
	for (row = 0; row < height; row++) {
		line = coverage + (size_t)(row * stride);
		sum = 0.0f;
		
		for (column = 0; column < width; column++) {
			sum += line[column];
			value = sum < 0.0f ? -sum : sum;
			value = value > 1.0f ? 1.0f : value;
			pixels[(size_t)(row * width + column)] = (uint8_t)(value * 255.0f + 0.5f);
		}
	}
	
	free(coverage);
	bitmap->pixels = pixels;
	bitmap->width = (uint32_t)width;
	bitmap->height = (uint32_t)height;
	bitmap->offset_x = (int32_t)left;
	bitmap->offset_y = (int32_t)top;
	return FONT_SUCCESS;
}

static void font_include_point(double* bounds, const double x, const double y)
{
	if (x < bounds[0]) {
		bounds[0] = x;
	}
	
	if (y < bounds[1]) {
		bounds[1] = y;
	}
	
	if (x > bounds[2]) {
		bounds[2] = x;
	}
	
	if (y > bounds[3]) {
		bounds[3] = y;
	}
}

static void font_draw_curve(float* coverage, const uint32_t width, const uint32_t height, const float x0, const float y0, const float control_x, const float control_y, const float x1, const float y1)
{
	const double ddx = (double)x0 - 2.0 * (double)control_x + (double)x1;
	const double ddy = (double)y0 - 2.0 * (double)control_y + (double)y1;
	const double error = ddx * ddx + ddy * ddy;
	constexpr double limit = 16.0 * FONT_CURVE_TOLERANCE * FONT_CURVE_TOLERANCE;
	uint32_t segments = 1;
	uint32_t i = 0;
	float t = 0.0f;
	float u = 0.0f;
	float px = x0;
	float py = y0;
	float qx = 0.0f;
	float qy = 0.0f;
	
	while (segments < FONT_MAXIMUM_CURVE_SEGMENTS && (double)segments * segments * segments * segments * limit < error) {
		segments++;
	}
	
	for (i = 1; i <= segments; i++) {
		t = (float)i / (float)segments;
		u = 1.0f - t;
		qx = u * u * x0 + 2.0f * u * t * control_x + t * t * x1;
		qy = u * u * y0 + 2.0f * u * t * control_y + t * t * y1;
		font_draw_line(coverage, width, height, px, py, qx, qy);
		px = qx;
		py = qy;
	}
}

static void font_draw_line(float* coverage, const uint32_t width, const uint32_t height, float x0, float y0, float x1, float y1)
{
	float* line = nullptr;
	float direction = 1.0f;
	float slope = 0.0f;
	float x = 0.0f;
	float next_x = 0.0f;
	float dy = 0.0f;
	float d = 0.0f;
	float left = 0.0f;
	float right = 0.0f;
	float left_floor = 0.0f;
	float right_ceil = 0.0f;
	float inverse = 0.0f;
	float a0 = 0.0f;
	float a1 = 0.0f;
	float a2 = 0.0f;
	float am = 0.0f;
	int64_t row = 0;
	int64_t row_end = 0;
	int64_t first = 0;
	int64_t last = 0;
	int64_t k = 0;
	
	if (y0 == y1) {
		return;
	}
	
	if (y0 > y1) {
		float swap = 0.0f;
		swap = x0; x0 = x1; x1 = swap;
		swap = y0; y0 = y1; y1 = swap;
		direction = -1.0f;
	}
	
	slope = (x1 - x0) / (y1 - y0);
	x = y0 < 0.0f ? x0 - y0 * slope : x0;
	row = y0 < 0.0f ? 0 : font_floor((double)y0);
	row_end = font_ceil((double)y1);
	
	if (row_end > (int64_t)height) {
		row_end = (int64_t)height;
	}
	
	while (row < row_end) {
		line = coverage + (size_t)row * ((size_t)width + 2u);
		dy = ((float)(row + 1) < y1 ? (float)(row + 1) : y1) - ((float)row > y0 ? (float)row : y0);
		next_x = x + slope * dy;
		d = dy * direction;
		left = x < next_x ? x : next_x;
		right = x < next_x ? next_x : x;
		left = left < 0.0f ? 0.0f : (left > (float)width ? (float)width : left);
		right = right < 0.0f ? 0.0f : (right > (float)width ? (float)width : right);
		left_floor = (float)font_floor((double)left);
		right_ceil = (float)font_ceil((double)right);
		first = (int64_t)left_floor;
		last = (int64_t)right_ceil;
		
		if (last <= first + 1) {
			am = 0.5f * (left + right) - left_floor;
			line[first] += d - d * am;
			line[first + 1] += d * am;
		}
		
		else {
			inverse = 1.0f / (right - left);
			a0 = 0.5f * inverse * (1.0f - (left - left_floor)) * (1.0f - (left - left_floor));
			am = 0.5f * inverse * (right - right_ceil + 1.0f) * (right - right_ceil + 1.0f);
			line[first] += d * a0;
			
			if (last == first + 2) {
				line[first + 1] += d * (1.0f - a0 - am);
			}
			
			else {
				a1 = inverse * (1.5f - (left - left_floor));
				line[first + 1] += d * (a1 - a0);
				
				for (k = first + 2; k < last - 1; k++) {
					line[k] += d * inverse;
				}
				
				a2 = a1 + (float)(last - first - 3) * inverse;
				line[last - 1] += d * (1.0f - a2 - am);
			}
			
			line[last] += d * am;
		}
		
		x = next_x;
		row++;
	}
}

static int font_has(const font* f, const uint64_t offset, const uint64_t length)
{
	return offset <= (uint64_t)f->size && length <= (uint64_t)f->size - offset;
}

static uint8_t font_u8(const font* f, const uint64_t offset)
{
	if (!font_has(f, offset, 1u)) {
		return 0;
	}
	
	return f->data[(size_t)offset];
}

static int8_t font_i8(const font* f, const uint64_t offset)
{
	const int32_t value = font_u8(f, offset);
	return (int8_t)(value >= 128 ? value - 256 : value);
}

static uint16_t font_u16(const font* f, const uint64_t offset)
{
	const uint8_t* p = nullptr;
	
	if (!font_has(f, offset, 2u)) {
		return 0;
	}
	
	p = f->data + (size_t)offset;
	return (uint16_t)(((uint32_t)p[0] << 8) | (uint32_t)p[1]);
}

static int16_t font_i16(const font* f, const uint64_t offset)
{
	const int32_t value = font_u16(f, offset);
	return (int16_t)(value >= 32768 ? value - 65536 : value);
}

static uint32_t font_u32(const font* f, const uint64_t offset)
{
	const uint8_t* p = nullptr;
	
	if (!font_has(f, offset, 4u)) {
		return 0u;
	}
	
	p = f->data + (size_t)offset;
	return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

static float font_f2dot14(const font* f, const uint64_t offset)
{
	return (float)font_i16(f, offset) / 16384.0f;
}

static int64_t font_floor(const double value)
{
	int64_t result = (int64_t)value;
	
	if ((double)result > value) {
		result--;
	}
	
	return result;
}

static int64_t font_ceil(const double value)
{
	int64_t result = (int64_t)value;
	
	if ((double)result < value) {
		result++;
	}
	
	return result;
}

