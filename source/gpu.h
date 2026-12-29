
/*
 *   Header [gpu.h]
 */

#ifndef GPU_HEADER_GUARD
#define GPU_HEADER_GUARD

#include "maths.h"
#include <SDL3/SDL.h>
#include <stdint.h>

typedef struct GPU GPU;
typedef struct GPU_Texture GPU_Texture;
typedef struct GPU_Buffer GPU_Buffer;

typedef struct {
	float m[16];
} GPU_Matrix;

typedef struct {
	MATHS_Vec2 position;
	MATHS_Vec2 texcoords;
	MATHS_Color color;
} GPU_Vertex;

typedef struct {
	MATHS_Vec2 from;
	MATHS_Vec2 to;
	uint32_t style;
} GPU_Line;

typedef struct {
	MATHS_Color color;
	float width;
} GPU_LineStyle;

typedef struct {
	const GPU_Texture* texture;
	const GPU_Texture* detail;
	float detail_size;
	float detail_strength;
	GPU_Matrix camera;
} GPU_DrawOptions;

typedef struct {
	const GPU_Texture* texture;
	MATHS_Color color;
	float edge;
	GPU_Matrix camera;
} GPU_LetterOptions;

constexpr static uint32_t GPU_QUAD_SIZE = 6u;
constexpr static MATHS_Vec2 GPU_QUAD[GPU_QUAD_SIZE] = {
	{ .x = 0.0f, .y = 0.0f }, { .x = 1.0f, .y = 0.0f }, { .x = 1.0f, .y = 1.0f },
	{ .x = 0.0f, .y = 0.0f }, { .x = 1.0f, .y = 1.0f }, { .x = 0.0f, .y = 1.0f },
};

[[nodiscard]] GPU*         GPU_Create(SDL_Window* window);
              void         GPU_Destroy(GPU* gpu);
              void         GPU_FrameBegin(GPU* gpu, MATHS_Color color);
              void         GPU_FrameEnd(GPU* gpu);
[[nodiscard]] MATHS_Vec2   GPU_FrameSize(const GPU* gpu);
[[nodiscard]] GPU_Matrix   GPU_FlatCamera(const GPU* gpu, MATHS_Vec2 position, float scale);

[[nodiscard]] GPU_Texture* GPU_TextureCreate(GPU* gpu, uint32_t width, uint32_t height, bool is_smooth);
              void         GPU_TextureDestroy(GPU_Texture* texture);
              void         GPU_TextureUpdate(GPU_Texture* texture, const uint32_t* pixels);
[[nodiscard]] GPU_Buffer*  GPU_BufferCreate(GPU* gpu, uint32_t item_size);
              void         GPU_BufferDestroy(GPU_Buffer* buffer);
              void         GPU_BufferUpdate(GPU_Buffer* buffer, const void* items, uint32_t count);

              void         GPU_TrianglesDraw(const GPU_Buffer* vertices, GPU_DrawOptions options);
              void         GPU_LettersDraw(const GPU_Buffer* vertices, GPU_LetterOptions options);
              void         GPU_LinesBegin(GPU* gpu, const GPU_Buffer* styles, GPU_Matrix camera);
              void         GPU_LinesDraw(const GPU_Buffer* lines);
              void         GPU_LinesEnd(GPU* gpu);

#endif /* GPU_HEADER_GUARD */

