
/*
 *   Source [main.c]
 */

#include "rose.h"
#include "game/map.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

typedef int8_t  Int8;
typedef int16_t Int16;
typedef int32_t Int32;
typedef int64_t Int64;

typedef uint8_t  uInt8;
typedef uint16_t uInt16;
typedef uint32_t uInt32;
typedef uint64_t uInt64;

static constexpr uInt32 PROVINCE_NONE = UINT32_MAX;

static constexpr float ZOOM_START = 0.001f;
static constexpr float ZOOM_MAXIMUM = 16.0f;
static constexpr float ZOOM_STEP = 1.2f;

typedef struct Palette {
	ROSE_Image* image;
	ROSE_Texture* texture;
	unsigned size;
	bool changed;
} Palette;

typedef struct Province {
	ROSE_Vec2 center;
	ROSE_Color color;
	struct { uInt32* array; uInt32 count; } neighbours;
} Province;

typedef struct World {
	ROSE_Image* province_image;
	struct { ROSE_Shape* shape; ROSE_Draw2D draw; Palette palette; } fills;
	struct { ROSE_Shape* shape; ROSE_Draw2D draw; Palette palette; } borders;
	struct { Province* array; uInt32 count; } provinces;
	uInt32 hovered;
} World;

static Palette PaletteCreate(const unsigned count, const ROSE_Color color)
{
	unsigned size = 1;
	
	while (size * size < count) {
		size++;
	}
	
	ROSE_Image* image = ROSE_ImageCreate(size, size);
	ROSE_ImageFill(image, color);
	
	return (Palette) {
		.image = image,
		.texture = ROSE_TextureCreate(image, ROSE_TEXTURE_DEFAULT),
		.size = size,
		.changed = false,
	};
}

static void PaletteDestroy(Palette* palette)
{
	ROSE_TextureDestroy(palette->texture);
	ROSE_ImageDestroy(palette->image);
	*palette = (Palette) {};
}

static ROSE_Vec2 PaletteTexcoords(const Palette* palette, const unsigned index)
{
	return (ROSE_Vec2) {
		.x = ((float)((unsigned)(index % palette->size)) + 0.5f) / (float)palette->size,
		.y = ((float)((unsigned)(index / palette->size)) + 0.5f) / (float)palette->size,
	};
}

static void PaletteSetColor(Palette* palette, const unsigned index, const ROSE_Color color)
{
	ROSE_ImageSetPixel(palette->image, index % palette->size, index / palette->size, color);
	palette->changed = true;
}

static void PaletteUpload(Palette* palette)
{
	if (palette->changed) {
		ROSE_TextureUpdate(palette->texture, palette->image);
		palette->changed = false;
	}
}

static void WorldSetProvinceColor(World* world, const unsigned index, const ROSE_Color color)
{
	PaletteSetColor(&world->fills.palette, index, color);
}

static void WorldSetBorderColor(World* world, const unsigned index, const ROSE_Color color)
{
	const ROSE_Color base = world->borders.draw.color;
	const bool is_base = color.r == base.r && color.g == base.g && color.b == base.b && color.a == base.a;
	
	PaletteSetColor(&world->borders.palette, index, is_base ? ROSE_COLOR_TRANS : color);
}

static World* WorldCreate(void)
{
	World* world = malloc(sizeof(World));
	world->province_image = ROSE_ImageLoadPNG("assets/textures/world.png");
	
	uint32_t width, height;
	ROSE_ImageSize(world->province_image, &width, &height);
	uint32_t* pixels = ROSE_ImageCopyPixels(world->province_image);
	
	MAP map = MAP_Create(pixels, width, height);
	world->provinces.array = malloc(map.provinces.count * sizeof(Province));
	world->provinces.count = map.provinces.count;
	world->hovered = PROVINCE_NONE;
	ROSE_ImageFreePixels(pixels);
	
	world->fills.draw = ROSE_DRAW2D_DEFAULT;
	world->fills.draw.scale = ZOOM_START;
	world->fills.palette = PaletteCreate(world->provinces.count, ROSE_COLOR_WHITE);
	
	world->borders.draw = ROSE_DRAW2D_DEFAULT;
	world->borders.draw.scale = ZOOM_START;
	world->borders.draw.primitive = ROSE_LINES;
	world->borders.draw.color = ROSE_COLOR_BLACK;
	world->borders.palette = PaletteCreate(world->provinces.count, ROSE_COLOR_TRANS);
	
	unsigned fill_total = 0;
	unsigned border_total = 0;
	
	for (unsigned i = 0; i < map.provinces.count; i++) {
		fill_total += map.provinces.array[i].triangles.count;
		border_total += map.provinces.array[i].lines.count;
	}
	
	ROSE_Vertex2D* fill_verts = malloc(fill_total * sizeof(ROSE_Vertex2D));
	ROSE_Vertex2D* border_verts = malloc(border_total * sizeof(ROSE_Vertex2D));
	unsigned fill_count = 0;
	unsigned border_count = 0;
	
	for (unsigned i = 0; i < map.provinces.count; i++) {
		const MAP_Province* map_prov = &map.provinces.array[i];
		
		Province province = {
			.center = { .x = map_prov->system_center.x, .y = map_prov->system_center.y },
			.color = ROSE_COLOR_RGBA(
				(uint8_t)(map_prov->system_color),
				(uint8_t)(map_prov->system_color >> 8),
				(uint8_t)(map_prov->system_color >> 16),
				(uint8_t)(map_prov->system_color >> 24)
			),
			.neighbours = {
				.array = malloc(map_prov->neighbours.count * sizeof(uInt32)),
				.count = map_prov->neighbours.count,
			},
		};
		
		for (unsigned n = 0; n < map_prov->neighbours.count; n++) {
			province.neighbours.array[n] = map_prov->neighbours.array[n];
		}
		
		const ROSE_Vec2 fill_texcoords = PaletteTexcoords(&world->fills.palette, i);
		const ROSE_Vec2 border_texcoords = PaletteTexcoords(&world->borders.palette, i);
		
		for (unsigned v = 0; v < map_prov->triangles.count; v++) {
			const MAP_Vertex2D vert = map_prov->triangles.vertices[v];
			fill_verts[fill_count++] = (ROSE_Vertex2D) {
				.position = { .x = vert.x, .y = vert.y },
				.texcoords = fill_texcoords,
				.color = ROSE_COLOR_WHITE,
			};
		}
		
		for (unsigned v = 0; v < map_prov->lines.count; v++) {
			const MAP_Vertex2D vert = map_prov->lines.vertices[v];
			border_verts[border_count++] = (ROSE_Vertex2D) {
				.position = { .x = vert.x, .y = vert.y },
				.texcoords = border_texcoords,
				.color = ROSE_COLOR_WHITE,
			};
		}
		
		world->provinces.array[i] = province;
		WorldSetProvinceColor(world, i, province.color);
	}
	
	world->fills.shape = ROSE_ShapeCreate(fill_verts, fill_count);
	world->borders.shape = ROSE_ShapeCreate(border_verts, border_count);
	
	free(fill_verts);
	free(border_verts);
	MAP_Destroy(&map);
	
	return world;
}

static void WorldDestroy(World* world)
{
	for (unsigned i = 0; i < world->provinces.count; i++) {
		free(world->provinces.array[i].neighbours.array);
	}
	
	ROSE_ShapeDestroy(world->fills.shape);
	ROSE_ShapeDestroy(world->borders.shape);
	PaletteDestroy(&world->fills.palette);
	PaletteDestroy(&world->borders.palette);
	ROSE_ImageDestroy(world->province_image);
	free(world->provinces.array);
	free(world);
}

static float ViewClamp(const float position, const float map_size, const float window_size)
{
	if (map_size < window_size) {
		return (window_size - map_size) * 0.5f;
	}
	
	return ROSE_Clamp(position, window_size - map_size, 0.0f);
}

static void WorldMoveView(World* world)
{
	unsigned width, height;
	ROSE_ImageSize(world->province_image, &width, &height);
	
	const ROSE_Vec2 window = ROSE_WindowSize();
	const float fit_x = window.x / (float)width;
	const float fit_y = window.y / (float)height;
	const float fit = (fit_x < fit_y) ? fit_x : fit_y;
	
	const float old_scale = world->fills.draw.scale;
	const float scale = ROSE_Clamp(old_scale * powf(ZOOM_STEP, ROSE_MouseScroll()), fit, ZOOM_MAXIMUM);
	ROSE_Vec2 position = world->fills.draw.position;
	
	if (ROSE_MousePressing(ROSE_MOUSE_MIDDLE)) {
		position = ROSE_Vec2Add(position, ROSE_MouseVelocity());
	}
	
	const ROSE_Vec2 mouse = ROSE_MousePosition();
	const ROSE_Vec2 offset = ROSE_Vec2Scale(ROSE_Vec2Sub(position, mouse), scale / old_scale);
	position = ROSE_Vec2Add(mouse, offset);
	position.x = ViewClamp(position.x, (float)width * scale, window.x);
	position.y = ViewClamp(position.y, (float)height * scale, window.y);
	
	world->fills.draw.scale = scale;
	world->fills.draw.position = position;
	world->borders.draw.scale = scale;
	world->borders.draw.position = position;
}

static uInt32 WorldProvinceAt(const World* world, const ROSE_Vec2 point)
{
	unsigned width, height;
	ROSE_ImageSize(world->province_image, &width, &height);
	
	const float x = (point.x - world->fills.draw.position.x) / world->fills.draw.scale;
	const float y = (point.y - world->fills.draw.position.y) / world->fills.draw.scale;
	const bool inside = x >= 0.0f && y >= 0.0f && x < (float)width && y < (float)height;
	
	if (inside) {
		const ROSE_Color color = ROSE_ImageGetPixel(world->province_image, (unsigned)x, (unsigned)y);
		
		for (unsigned i = 0; i < world->provinces.count; i++) {
			const ROSE_Color other = world->provinces.array[i].color;
			
			if (color.r == other.r && color.g == other.g && color.b == other.b) {
				return i;
			}
		}
	}
	
	return PROVINCE_NONE;
}

static void WorldHover(World* world)
{
	const uInt32 hovered = WorldProvinceAt(world, ROSE_MousePosition());
	
	if (hovered == world->hovered) {
		return;
	}
	
	if (world->hovered != PROVINCE_NONE) {
		const Province* province = &world->provinces.array[world->hovered];
		WorldSetProvinceColor(world, world->hovered, province->color);
		
		for (unsigned i = 0; i < province->neighbours.count; i++) {
			const uInt32 neighbour = province->neighbours.array[i];
			WorldSetProvinceColor(world, neighbour, world->provinces.array[neighbour].color);
		}
	}
	
	if (hovered != PROVINCE_NONE) {
		const Province* province = &world->provinces.array[hovered];
		WorldSetProvinceColor(world, hovered, ROSE_COLOR_RED);
		
		for (unsigned i = 0; i < province->neighbours.count; i++) {
			WorldSetProvinceColor(world, province->neighbours.array[i], ROSE_COLOR_WHITE);
		}
	}
	
	world->hovered = hovered;
}

static void WorldDraw(World* world)
{
	PaletteUpload(&world->fills.palette);
	PaletteUpload(&world->borders.palette);
	
	ROSE_Draw2D fills = world->fills.draw;
	fills.texture = world->fills.palette.texture;
	
	ROSE_Draw2D custom_borders = world->borders.draw;
	custom_borders.texture = world->borders.palette.texture;
	custom_borders.color = ROSE_COLOR_WHITE;
	
	ROSE_ShapeDraw(world->fills.shape, fills);
	ROSE_ShapeDraw(world->borders.shape, world->borders.draw);
	ROSE_ShapeDraw(world->borders.shape, custom_borders);
}

int main(void)
{
	ROSE_Init("My Window", 1920, 1080);
	
	World* world = WorldCreate();
	
	while (ROSE_WindowIsOpen()) {
		ROSE_WindowClearFrame(ROSE_COLOR_RGBA(0, 0, 100, 255));
		WorldMoveView(world);
		WorldHover(world);
		WorldDraw(world);
		ROSE_WindowRenderFrame();
	}
	
	WorldDestroy(world);
	ROSE_Quit();
}

