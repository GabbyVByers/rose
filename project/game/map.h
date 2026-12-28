
/*
 * map.h
 */

#ifndef MAP_INCLUDE_GUARD
#define MAP_INCLUDE_GUARD

#include <stdint.h>

typedef struct {
	float x;
	float y;
} MAP_Vertex2D;

typedef struct {
	uint32_t system_color;
	MAP_Vertex2D system_center;
	struct { uint32_t* array; uint32_t count; } neighbours;
	struct { MAP_Vertex2D* vertices; uint32_t count; } lines;
	struct { MAP_Vertex2D* vertices; uint32_t count; } triangles;
} MAP_Province;

typedef struct {
	uint32_t width, height;
	struct { MAP_Province* array; uint32_t count; } provinces;
} MAP;

MAP MAP_Create(const uint32_t* pixels, uint32_t width, uint32_t height);
void MAP_Destroy(MAP* map);

#endif /* MAP_INCLUDE_GUARD */

