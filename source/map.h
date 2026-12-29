
/*
 *   Header [map.h]
 */

#ifndef MAP_HEADER_GUARD
#define MAP_HEADER_GUARD

#include "gpu.h"
#include <stdint.h>

typedef struct MAP MAP;

typedef struct {
	uint32_t left;
	uint32_t top;
	uint32_t right;
	uint32_t bottom;
} MAP_Box;

typedef struct {
	uint32_t system_color;
	uint32_t area;
	uint32_t piece_count;
	bool coastal;
	MAP_Box box;
	MATHS_Vec2 center;
	struct { const uint32_t* array; uint32_t count; } neighbours;
} MAP_Province;

constexpr static uint32_t MAP_NONE = UINT32_MAX;
constexpr static uint32_t MAP_PIXEL_OCEAN = 0xFF640000u;

[[nodiscard]] MAP*                MAP_Create(GPU* gpu, const uint32_t* pixels, uint32_t width, uint32_t height);
              void                MAP_Destroy(MAP* map);
              void                MAP_Update(MAP* map, bool has_mouse);
              void                MAP_Refresh(MAP* map);
              void                MAP_Draw(MAP* map);
              void                MAP_SetGrain(MAP* map, float size, float strength);
              void                MAP_SetBorders(MAP* map, float inner_width, float outer_width, float highlight_extra);
              void                MAP_Focus(MAP* map, MATHS_Vec2 map_point, float zoom);
[[nodiscard]] float               MAP_Zoom(const MAP* map);
              void                MAP_Size(const MAP* map, uint32_t* out_width, uint32_t* out_height);
[[nodiscard]] GPU_Matrix          MAP_Camera(const MAP* map);
[[nodiscard]] MATHS_Vec2          MAP_ToScreen(const MAP* map, MATHS_Vec2 map_point);
[[nodiscard]] MATHS_Vec2          MAP_FromScreen(const MAP* map, MATHS_Vec2 screen_point);
              void                MAP_ReadPixels(const MAP* map, uint32_t* out_pixels);
              void                MAP_Paint(MAP* map, uint32_t x, uint32_t y, uint32_t province);

[[nodiscard]] uint32_t            MAP_ProvinceCreate(MAP* map);
[[nodiscard]] uint32_t            MAP_ProvinceCount(const MAP* map);
[[nodiscard]] const MAP_Province* MAP_ProvinceGet(const MAP* map, uint32_t province);
[[nodiscard]] uint32_t            MAP_ProvinceAt(const MAP* map, MATHS_Vec2 screen_point);
[[nodiscard]] uint32_t            MAP_ProvinceAtPixel(const MAP* map, uint32_t x, uint32_t y);
[[nodiscard]] uint32_t            MAP_ProvinceFind(const MAP* map, uint32_t system_color);
              void                MAP_ProvinceSetColor(MAP* map, uint32_t province, MATHS_Color color);
              void                MAP_ProvinceSetGroup(MAP* map, uint32_t province, uint32_t group);
              void                MAP_ProvinceHighlight(MAP* map, uint32_t province, MATHS_Color color);
              void                MAP_ProvinceHighlightBorder(MAP* map, uint32_t province, MATHS_Color color);

#endif /* MAP_HEADER_GUARD */

