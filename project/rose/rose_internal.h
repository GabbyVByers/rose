
/*
 *   Header [rose_internal.h]
 */

#ifndef ROSE_INTERNAL_HEADER_GUARD
#define ROSE_INTERNAL_HEADER_GUARD

#include "SDL3/SDL.h"
#include "rose.h"
#include "png.h"
#include "font.h"

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <limits.h>

#ifdef NDEBUG
#ifndef ROSE_RELEASE
#define ROSE_RELEASE
#endif
#else
#ifndef ROSE_DEBUG
#define ROSE_DEBUG
#endif
#endif

#define SDL_CHECK(expr)                               \
do { if (!((expr))) {                                 \
	fprintf(stderr, "> SDL CHECK FAILED\n");          \
	fprintf(stderr, "> MSSG: %s\n", SDL_GetError());  \
	fprintf(stderr, "> EXPR: %s\n", #expr);           \
	fprintf(stderr, "> FILE: %s\n", __FILE_NAME__);   \
	fprintf(stderr, "> LINE: %d\n", __LINE__);        \
	exit(EXIT_FAILURE);                               \
}} while (0)

#define ROSE_ASSERT(expr)                             \
do { if (!((expr))) {                                 \
	fprintf(stderr, "> ROSE ASSERT VIOLATED\n");      \
	fprintf(stderr, "> EXPR: %s\n", #expr);           \
	fprintf(stderr, "> FILE: %s\n", __FILE_NAME__);   \
	fprintf(stderr, "> LINE: %d\n", __LINE__);        \
	exit(EXIT_FAILURE);                               \
}} while (0)

#define ROSE_CHECK_ALIVE(expected)                    \
do { if (rose__alive != (expected)) {                 \
	fprintf(stderr, "> ROSE CALL ORDER VIOLATED\n");  \
	fprintf(stderr, "> FILE: %s\n", __FILE_NAME__);   \
	fprintf(stderr, "> LINE: %d\n", __LINE__);        \
	exit(EXIT_FAILURE);                               \
}} while (0)

#define ROSE_CHECK_FRAME(expected)                    \
do { if (rose__frame != (expected)) {                 \
	fprintf(stderr, "> ROSE CALL ORDER VIOLATED\n");  \
	fprintf(stderr, "> FILE: %s\n", __FILE_NAME__);   \
	fprintf(stderr, "> LINE: %d\n", __LINE__);        \
	exit(EXIT_FAILURE);                               \
}} while (0)

#define PNG_CHECK(expr)                                                      \
do { const int rose___status = (expr); if (rose___status != PNG_SUCCESS) {   \
	fprintf(stderr, "> PNG CHECK FAILED\n");                                 \
	fprintf(stderr, "> MSSG: %s\n", png_error(rose___status));               \
	fprintf(stderr, "> EXPR: %s\n", #expr);                                  \
	fprintf(stderr, "> FILE: %s\n", __FILE_NAME__);                          \
	fprintf(stderr, "> LINE: %d\n", __LINE__);                               \
	exit(EXIT_FAILURE);                                                      \
}} while (0)

#define FONT_CHECK(expr)                                                     \
do { const int rose___status = (expr); if (rose___status != FONT_SUCCESS) {  \
	fprintf(stderr, "> FONT CHECK FAILED\n");                                \
	fprintf(stderr, "> MSSG: %s\n", font_error(rose___status));              \
	fprintf(stderr, "> EXPR: %s\n", #expr);                                  \
	fprintf(stderr, "> FILE: %s\n", __FILE_NAME__);                          \
	fprintf(stderr, "> LINE: %d\n", __LINE__);                               \
	exit(EXIT_FAILURE);                                                      \
}} while (0)

#ifdef min
#undef min
#endif

#ifdef max
#undef max
#endif

#ifdef ROSE_DEFINE_GLOBALS
#define ROSE_GLOBAL(type, name) type name = {};
#else
#define ROSE_GLOBAL(type, name) extern type name;
#endif

static constexpr unsigned ROSE_VERTICES_PER_QUAD   = 6u;
static constexpr unsigned ROSE_FONT_GLYPH_COUNT    = 256u;
static constexpr unsigned ROSE_MOUSE_BUTTON_COUNT  = SDL_BUTTON_X2 + 1u;
static constexpr uint64_t ROSE_FPS_INTERVAL_NS     = SDL_NS_PER_SECOND / 2;
static constexpr unsigned ROSE_MIN_SCREEN_SIZE     = 32u;
static constexpr float    ROSE_SAMPLER_MAX_LOD     = 1000.0f;

ROSE_GLOBAL(bool, rose__alive)
ROSE_GLOBAL(bool, rose__frame)
ROSE_GLOBAL(bool, rose__minimized)
ROSE_GLOBAL(bool, rose__open)

ROSE_GLOBAL(uint64_t, rose__start_ticks)
ROSE_GLOBAL(uint64_t, rose__frame_ticks)
ROSE_GLOBAL(float, rose__frame_delta)
ROSE_GLOBAL(uint64_t, rose__fps_ticks)
ROSE_GLOBAL(unsigned, rose__fps_frames)
ROSE_GLOBAL(float, rose__fps)

ROSE_GLOBAL(bool, rose__key_pressed[SDL_SCANCODE_COUNT])
ROSE_GLOBAL(bool, rose__key_released[SDL_SCANCODE_COUNT])
ROSE_GLOBAL(bool, rose__mouse_pressed[ROSE_MOUSE_BUTTON_COUNT])
ROSE_GLOBAL(bool, rose__mouse_released[ROSE_MOUSE_BUTTON_COUNT])
ROSE_GLOBAL(float, rose__mouse_scroll)
ROSE_GLOBAL(ROSE_Vec2, rose__mouse_velocity)

ROSE_GLOBAL(SDL_Window*, rose__window)
ROSE_GLOBAL(SDL_GPUDevice*, rose__device)
ROSE_GLOBAL(SDL_GPUCommandBuffer*, rose__command_buffer)
ROSE_GLOBAL(SDL_GPUTexture*, rose__swapchain_texture)
ROSE_GLOBAL(uint32_t, rose__swapchain_width)
ROSE_GLOBAL(uint32_t, rose__swapchain_height)
ROSE_GLOBAL(SDL_GPURenderPass*, rose__render_pass)

ROSE_GLOBAL(SDL_GPUTexture*, rose__depth_texture)
ROSE_GLOBAL(SDL_GPUTextureFormat, rose__depth_format)
ROSE_GLOBAL(uint32_t, rose__depth_width)
ROSE_GLOBAL(uint32_t, rose__depth_height)

ROSE_GLOBAL(SDL_GPUGraphicsPipeline*, rose__pipelines_2d[ROSE_PRIMITIVE_COUNT])
ROSE_GLOBAL(SDL_GPUGraphicsPipeline*, rose__pipelines_3d[ROSE_PRIMITIVE_COUNT])
ROSE_GLOBAL(SDL_GPUGraphicsPipeline*, rose__bound_pipeline)
ROSE_GLOBAL(SDL_GPUSampler*, rose__samplers[ROSE_FILTER_COUNT][ROSE_WRAP_COUNT])
ROSE_GLOBAL(SDL_GPUTexture*, rose__white_texture)
ROSE_GLOBAL(SDL_GPUBuffer*, rose__quad_buffer)
ROSE_GLOBAL(SDL_GPUTransferBuffer*, rose__upload_buffer)

ROSE_GLOBAL(unsigned, rose__texture_count)
ROSE_GLOBAL(unsigned, rose__shape_count)
ROSE_GLOBAL(unsigned, rose__sprite_count)
ROSE_GLOBAL(unsigned, rose__font_count)
ROSE_GLOBAL(unsigned, rose__text_count)
ROSE_GLOBAL(unsigned, rose__mesh_count)

typedef struct ROSE_DrawUniforms {
	float tint[4];
	float uv_rect[4];
	float screen[2];
	float offset[2];
	float scale[2];
	float pivot[2];
	float rotation;
	float padding[3];
} ROSE_DrawUniforms;

typedef struct ROSE_MeshUniforms {
	ROSE_Matrix mvp;
	float tint[4];
} ROSE_MeshUniforms;

typedef struct ROSE_Image {
	unsigned width;
	unsigned height;
	uint32_t* pixels;
} ROSE_Image;

typedef struct ROSE_Texture {
	unsigned width;
	unsigned height;
	unsigned sprites;
	ROSE_TextureOptions options;
	SDL_GPUTexture* handle;
} ROSE_Texture;

typedef struct ROSE_Shape {
	unsigned count;
	unsigned capacity;
	SDL_GPUBuffer* buffer;
} ROSE_Shape;

typedef struct ROSE_Sprite {
	unsigned tex_u;
	unsigned tex_v;
	unsigned tex_du;
	unsigned tex_dv;
	ROSE_Texture* texture;
} ROSE_Sprite;

typedef struct ROSE_Glyph {
	unsigned x;
	unsigned y;
	unsigned width;
	unsigned height;
	int xoff;
	int yoff;
	float advance;
	uint32_t index;
} ROSE_Glyph;

typedef struct ROSE_Font {
	font* face;
	float scale;
	int ascent;
	int descent;
	int line_height;
	unsigned texts;
	ROSE_Glyph glyphs[ROSE_FONT_GLYPH_COUNT];
	ROSE_Glyph missing;
	ROSE_Texture atlas;
} ROSE_Font;

typedef struct ROSE_Text {
	ROSE_Font* font;
	SDL_GPUBuffer* buffer;
	unsigned capacity;
	unsigned count;
	unsigned width;
	unsigned height;
} ROSE_Text;

typedef struct ROSE_Mesh {
	unsigned count;
	unsigned capacity;
	SDL_GPUBuffer* buffer;
} ROSE_Mesh;

SDL_GPUTexture* ROSE__TextureCreate(const uint32_t* pixels, unsigned width, unsigned height, bool mipmaps);
void            ROSE__TextureUpload(SDL_GPUTexture* texture, const uint32_t* pixels, unsigned width, unsigned height, bool mipmaps);
SDL_GPUBuffer*  ROSE__VertexBufferCreate(uint32_t size);
void            ROSE__VertexBufferGrow(SDL_GPUBuffer** buffer, unsigned* capacity, unsigned count, size_t stride);
void            ROSE__VertexBufferUpload(SDL_GPUBuffer* buffer, const void* data, uint32_t size);
char*           ROSE__PathResolve(const char* path);
void            ROSE__PathFree(char* path);
void            ROSE__ShaderLoad(const char* path, uint8_t** out_code, size_t* out_size);
SDL_GPUShader*  ROSE__ShaderCreate(const uint8_t* code, size_t size, SDL_GPUShaderStage stage, uint32_t sampler_count, uint32_t uniform_count);
void            ROSE__PipelinesCreate(void);
void            ROSE__PipelineBind(SDL_GPUGraphicsPipeline* pipeline);
void            ROSE__Draw(SDL_GPUBuffer* buffer, unsigned count, ROSE_Primitive primitive, SDL_GPUTexture* texture, SDL_GPUSampler* sampler, ROSE_DrawUniforms uniforms);

#endif /* ROSE_INTERNAL_HEADER_GUARD */

