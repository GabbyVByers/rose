
/*
 *   Header [engine.h]
 */

#ifndef ENGINE_HEADER_GUARD
#define ENGINE_HEADER_GUARD

#include <SDL3/SDL.h>
#include <stdint.h>

#define ENGINE_COLOR_RGBA(red, green, blue, alpha) ((ENGINE_Color) { \
	.r = (float)(red) / 255.0f, \
	.g = (float)(green) / 255.0f, \
	.b = (float)(blue) / 255.0f, \
	.a = (float)(alpha) / 255.0f })

typedef struct ENGINE ENGINE;
typedef struct ENGINE_Texture ENGINE_Texture;
typedef struct ENGINE_Mesh ENGINE_Mesh;

typedef enum {
	ENGINE_TRIANGLES,
	ENGINE_LINES,
	ENGINE_PRIMITIVE_COUNT,
} ENGINE_Primitive;

typedef struct {
	float x;
	float y;
} ENGINE_Vec2;

typedef struct {
	float m[16];
} ENGINE_Matrix;

typedef struct {
	float r;
	float g;
	float b;
	float a;
} ENGINE_Color;

typedef struct {
	ENGINE_Vec2 position;
	ENGINE_Vec2 texcoords;
	ENGINE_Color color;
} ENGINE_Vertex;

typedef struct {
	const ENGINE_Texture* texture;
	ENGINE_Matrix camera;
	ENGINE_Primitive primitive;
} ENGINE_DrawOptions;

typedef struct {
	SDL_Keycode key;
	bool is_control;
	bool is_shift;
	char text[32];
} ENGINE_Typed;

static constexpr ENGINE_Color ENGINE_COLOR_WHITE = { .r = 1.0f, .g = 1.0f, .b = 1.0f, .a = 1.0f };
static constexpr ENGINE_Color ENGINE_COLOR_BLACK = { .r = 0.0f, .g = 0.0f, .b = 0.0f, .a = 1.0f };
static constexpr ENGINE_Color ENGINE_COLOR_RED   = { .r = 1.0f, .g = 0.0f, .b = 0.0f, .a = 1.0f };
static constexpr ENGINE_Color ENGINE_COLOR_CLEAR = { .r = 1.0f, .g = 1.0f, .b = 1.0f, .a = 0.0f };

[[nodiscard]] ENGINE*             ENGINE_Create(const char* title, int width, int height);
              void                ENGINE_Destroy(ENGINE* engine);
[[nodiscard]] bool                ENGINE_FrameBegin(ENGINE* engine, ENGINE_Color color);
              void                ENGINE_FrameEnd(ENGINE* engine);
[[nodiscard]] double              ENGINE_Time(void);
[[nodiscard]] SDL_Window*         ENGINE_WindowHandle(const ENGINE* engine);
[[nodiscard]] ENGINE_Vec2         ENGINE_WindowSize(const ENGINE* engine);
[[nodiscard]] float               ENGINE_WindowFPS(const ENGINE* engine);

[[nodiscard]] bool                ENGINE_MousePressing(const ENGINE* engine, uint32_t button);
[[nodiscard]] bool                ENGINE_MousePressed(const ENGINE* engine, uint32_t button);
[[nodiscard]] bool                ENGINE_MouseReleased(const ENGINE* engine, uint32_t button);
[[nodiscard]] ENGINE_Vec2         ENGINE_MousePosition(const ENGINE* engine);
[[nodiscard]] ENGINE_Vec2         ENGINE_MouseVelocity(const ENGINE* engine);
[[nodiscard]] float               ENGINE_MouseScroll(const ENGINE* engine);
[[nodiscard]] bool                ENGINE_KeyboardPressing(const ENGINE* engine, SDL_Scancode key);
[[nodiscard]] bool                ENGINE_KeyboardPressed(const ENGINE* engine, SDL_Scancode key);
[[nodiscard]] const ENGINE_Typed* ENGINE_KeyboardTyped(const ENGINE* engine, uint32_t* out_count);

[[nodiscard]] ENGINE_Texture*     ENGINE_TextureCreate(ENGINE* engine, uint32_t width, uint32_t height, bool is_smooth);
              void                ENGINE_TextureDestroy(ENGINE_Texture* texture);
              void                ENGINE_TextureUpdate(ENGINE_Texture* texture, const uint32_t* pixels);
[[nodiscard]] ENGINE_Mesh*        ENGINE_MeshCreate(ENGINE* engine);
              void                ENGINE_MeshDestroy(ENGINE_Mesh* mesh);
              void                ENGINE_MeshUpdate(ENGINE_Mesh* mesh, const ENGINE_Vertex* vertices, uint32_t count);
              void                ENGINE_MeshDraw(const ENGINE_Mesh* mesh, ENGINE_DrawOptions options);
[[nodiscard]] ENGINE_Matrix       ENGINE_FlatCamera(const ENGINE* engine, ENGINE_Vec2 position, float scale);

[[nodiscard]] uint32_t            ENGINE_ColorPixel(ENGINE_Color color);
[[nodiscard]] float               ENGINE_Clamp(float value, float minimum, float maximum);
[[nodiscard]] float               ENGINE_Lerp(float from, float to, float t);
[[nodiscard]] ENGINE_Vec2         ENGINE_Vec2Add(ENGINE_Vec2 a, ENGINE_Vec2 b);
[[nodiscard]] ENGINE_Vec2         ENGINE_Vec2Sub(ENGINE_Vec2 a, ENGINE_Vec2 b);
[[nodiscard]] ENGINE_Vec2         ENGINE_Vec2Scale(ENGINE_Vec2 vec, float scale);
[[nodiscard]] ENGINE_Vec2         ENGINE_Vec2Lerp(ENGINE_Vec2 from, ENGINE_Vec2 to, float t);
[[nodiscard]] float               ENGINE_Vec2Dot(ENGINE_Vec2 a, ENGINE_Vec2 b);
[[nodiscard]] float               ENGINE_Vec2Distance(ENGINE_Vec2 a, ENGINE_Vec2 b);
[[nodiscard]] ENGINE_Vec2         ENGINE_Vec2Normalize(ENGINE_Vec2 vec);

#endif /* ENGINE_HEADER_GUARD */

