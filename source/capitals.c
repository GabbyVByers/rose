
/*
 *   Source [capitals.c]
 */

#include "capitals.h"
#include "memory.h"
#include <math.h>
#include <stdlib.h>

constexpr static float CAPITALS_SIZE = 24.0f;
constexpr static float CAPITALS_LEG = 9.5f;
constexpr static float CAPITALS_WAIST = 3.8f;
constexpr static float CAPITALS_LEG_ANGLE = 1.2566371f;
constexpr static float CAPITALS_OUTLINE = 1.3f;
constexpr static MATHS_Color CAPITALS_LIGHT = { .r = 1.0f, .g = 0.86f, .b = 0.36f, .a = 1.0f };
constexpr static MATHS_Color CAPITALS_DARK = { .r = 0.8f, .g = 0.52f, .b = 0.09f, .a = 1.0f };
constexpr static MATHS_Color CAPITALS_OUTLINE_COLOR = { .r = 0.16f, .g = 0.09f, .b = 0.02f, .a = 1.0f };

struct CAPITALS {
	GPU* gpu;
	GPU_Texture* star;
	uint32_t size;
	GPU_Buffer* buffer;
	struct { GPU_Vertex* array; uint32_t count; uint32_t capacity; } vertices;
};

static void capitals_bake_star(CAPITALS*, uint32_t);
static MATHS_Color capitals_star_color(MATHS_Vec2, float);

/*
 *   API
 */

CAPITALS* CAPITALS_Create(GPU* const gpu)
{
	CAPITALS* const capitals = MEMORY_CREATE(CAPITALS, 1);
	capitals->gpu = gpu;
	capitals->buffer = GPU_BufferCreate(gpu, sizeof(GPU_Vertex));
	return capitals;
}

void CAPITALS_Destroy(CAPITALS* const capitals)
{
	if (capitals == nullptr) {
		return;
	}
	
	GPU_TextureDestroy(capitals->star);
	GPU_BufferDestroy(capitals->buffer);
	free(capitals->vertices.array);
	free(capitals);
}

void CAPITALS_Draw(CAPITALS* const capitals, const SCENARIO* const scenario)
{
	const float size = roundf(settings.stars_size);
	uint32_t i = 0, k = 0;
	capitals->vertices.count = 0;
	
	if (capitals->size != (uint32_t)size) {
		capitals_bake_star(capitals, (uint32_t)size);
	}
	
	for (i = 0; i < scenario->world->countries.count; i++) {
		const uint32_t capital = SCENARIO_CountryCapital(scenario, i);
		
		if (capital != WORLD_NONE) {
			const MATHS_Vec2 center = MAP_ToScreen(scenario->map, MAP_ProvinceGet(scenario->map, capital)->center);
			const float left = roundf(center.x - size * 0.5f), top = roundf(center.y - size * 0.5f);
			
			for (k = 0; k < GPU_QUAD_SIZE; k++) {
				MEMORY_PUSH(&capitals->vertices, (GPU_Vertex) {
					.position = { .x = left + GPU_QUAD[k].x * size, .y = top + GPU_QUAD[k].y * size },
					.texcoords = GPU_QUAD[k],
					.color = MATHS_COLOR_WHITE,
				});
			}
		}
	}
	
	GPU_BufferUpdate(capitals->buffer, capitals->vertices.array, capitals->vertices.count);
	GPU_TrianglesDraw(capitals->buffer, (GPU_DrawOptions) {
		.texture = capitals->star,
		.camera = GPU_FlatCamera(capitals->gpu, (MATHS_Vec2) { .x = 0.0f }, 1.0f),
	});
}

/*
 *   Internal
 */

static void capitals_bake_star(CAPITALS* const capitals, const uint32_t size)
{
	uint32_t* const pixels = MEMORY_CREATE(uint32_t, (size_t)size * (size_t)size);
	const float scale = (float)size / CAPITALS_SIZE, middle = (float)size * 0.5f;
	uint32_t i = 0;
	
	for (i = 0; i < size * size; i++) {
		const MATHS_Vec2 point = { .x = (float)(i % size) + 0.5f - middle, .y = (float)(i / size) + 0.5f - middle };
		pixels[i] = MATHS_ColorPixel(capitals_star_color(MATHS_Vec2Scale(point, 1.0f / scale), scale));
	}
	
	GPU_TextureDestroy(capitals->star);
	capitals->star = GPU_TextureCreate(capitals->gpu, size, size, false);
	capitals->size = size;
	GPU_TextureUpdate(capitals->star, pixels);
	free(pixels);
}

static MATHS_Color capitals_star_color(const MATHS_Vec2 point, const float scale)
{
	const float angle = atan2f(point.x, -point.y), distance = hypotf(point.x, point.y);
	const float turn = angle - roundf(angle / CAPITALS_LEG_ANGLE) * CAPITALS_LEG_ANGLE;
	const float to_ridge = distance * sinf(fabsf(turn)), to_valley = distance * sinf(CAPITALS_LEG_ANGLE * 0.5f - fabsf(turn));
	const MATHS_Vec2 tip = { .x = CAPITALS_LEG, .y = 0.0f };
	const MATHS_Vec2 edge = { .x = CAPITALS_WAIST * cosf(CAPITALS_LEG_ANGLE * 0.5f) - tip.x, .y = CAPITALS_WAIST * sinf(CAPITALS_LEG_ANGLE * 0.5f) };
	const MATHS_Vec2 from_tip = { .x = distance * cosf(turn) - tip.x, .y = to_ridge };
	const float along = MATHS_Clamp(MATHS_Vec2Dot(from_tip, edge) / MATHS_Vec2Dot(edge, edge), 0.0f, 1.0f);
	const float outside = copysignf(MATHS_Vec2Distance(from_tip, MATHS_Vec2Scale(edge, along)), from_tip.x * edge.y - from_tip.y * edge.x);
	const float shade = MATHS_Clamp(0.5f + copysignf(fminf(to_ridge, to_valley), turn) * scale, 0.0f, 1.0f);
	MATHS_Color color = MATHS_ColorLerp(CAPITALS_LIGHT, CAPITALS_DARK, shade);
	color = MATHS_ColorLerp(color, CAPITALS_OUTLINE_COLOR, MATHS_Clamp(0.5f + outside * scale, 0.0f, 1.0f));
	color.a = MATHS_Clamp(0.5f + (CAPITALS_OUTLINE - outside) * scale, 0.0f, 1.0f);
	return color;
}

