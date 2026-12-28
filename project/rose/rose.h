
/*
 *   Header [rose.h]
 */

#ifndef ROSE_ROSE_HEADER_GUARD
#define ROSE_ROSE_HEADER_GUARD

#include "rose_math.h"
#include "rose_enums.h"
#include <stdint.h>

#ifdef NDEBUG
#ifndef ROSE_RELEASE
#define ROSE_RELEASE
#endif
#else
#ifndef ROSE_DEBUG
#define ROSE_DEBUG
#endif
#endif

#define ROSE__PRINTF(FORMAT, ARGS) \
__attribute__((format(gnu_printf, FORMAT, ARGS)))

#define ROSE_COLOR_RGBA(R, G, B, A) \
((ROSE_Color) {                     \
.r = (((float)(R)) / 255.0f),       \
.g = (((float)(G)) / 255.0f),       \
.b = (((float)(B)) / 255.0f),       \
.a = (((float)(A)) / 255.0f), })

#define ROSE_COLOR_RGBA_CONSTEXPR(R, G, B, A) \
((constexpr ROSE_Color) {                     \
.r = (((float)(R)) / 255.0f),                 \
.g = (((float)(G)) / 255.0f),                 \
.b = (((float)(B)) / 255.0f),                 \
.a = (((float)(A)) / 255.0f), })

typedef struct ROSE_Image   ROSE_Image;
typedef struct ROSE_Texture ROSE_Texture;
typedef struct ROSE_Shape   ROSE_Shape;
typedef struct ROSE_Sprite  ROSE_Sprite;
typedef struct ROSE_Font    ROSE_Font;
typedef struct ROSE_Text    ROSE_Text;
typedef struct ROSE_Mesh    ROSE_Mesh;

typedef struct ROSE_Color {
	float r;
	float g;
	float b;
	float a;
} ROSE_Color;

typedef struct ROSE_Vertex2D {
	ROSE_Vec2 position;
	ROSE_Vec2 texcoords;
	ROSE_Color color;
} ROSE_Vertex2D;

typedef struct ROSE_Vertex3D {
	ROSE_Vec3 position;
	ROSE_Vec2 texcoords;
	ROSE_Color color;
} ROSE_Vertex3D;

typedef struct ROSE_TextureOptions {
	ROSE_Filter filter;
	ROSE_Wrap wrap;
	bool mipmaps;
} ROSE_TextureOptions;

typedef struct ROSE_Draw2D {
	ROSE_Vec2 position;
	float scale;
	float rotation;
	bool centered;
	ROSE_Color color;
	const ROSE_Texture* texture;
	ROSE_Primitive primitive;
} ROSE_Draw2D;

typedef struct ROSE_Draw3D {
	ROSE_Vec3 position;
	float scale;
	ROSE_Quat orientation;
	ROSE_Color color;
	const ROSE_Texture* texture;
	ROSE_Primitive primitive;
} ROSE_Draw3D;

typedef struct ROSE_Camera {
	float fov_degrees;
	float near_plane;
	float far_plane;
	ROSE_Vec3 position;
	ROSE_Quat orientation;
} ROSE_Camera;

constexpr static ROSE_Color ROSE_COLOR_WHITE  = ((ROSE_Color) { .r = 1.0f, .g = 1.0f, .b = 1.0f, .a = 1.0f });
constexpr static ROSE_Color ROSE_COLOR_BLACK  = ((ROSE_Color) { .r = 0.0f, .g = 0.0f, .b = 0.0f, .a = 1.0f });
constexpr static ROSE_Color ROSE_COLOR_RED    = ((ROSE_Color) { .r = 1.0f, .g = 0.0f, .b = 0.0f, .a = 1.0f });
constexpr static ROSE_Color ROSE_COLOR_GREEN  = ((ROSE_Color) { .r = 0.0f, .g = 1.0f, .b = 0.0f, .a = 1.0f });
constexpr static ROSE_Color ROSE_COLOR_BLUE   = ((ROSE_Color) { .r = 0.0f, .g = 0.0f, .b = 1.0f, .a = 1.0f });
constexpr static ROSE_Color ROSE_COLOR_CYAN   = ((ROSE_Color) { .r = 0.0f, .g = 1.0f, .b = 1.0f, .a = 1.0f });
constexpr static ROSE_Color ROSE_COLOR_PURPLE = ((ROSE_Color) { .r = 1.0f, .g = 0.0f, .b = 1.0f, .a = 1.0f });
constexpr static ROSE_Color ROSE_COLOR_YELLOW = ((ROSE_Color) { .r = 1.0f, .g = 1.0f, .b = 0.0f, .a = 1.0f });
constexpr static ROSE_Color ROSE_COLOR_TRANS  = ((ROSE_Color) { .r = 1.0f, .g = 1.0f, .b = 1.0f, .a = 0.0f });

constexpr static ROSE_TextureOptions ROSE_TEXTURE_DEFAULT = {
	.filter      = ROSE_FILTER_NEAREST,
	.wrap        = ROSE_WRAP_CLAMP,
	.mipmaps     = false,
};

constexpr static ROSE_Draw2D ROSE_DRAW2D_DEFAULT = {
	.position    = ROSE_VEC2_ZERO,
	.scale       = 1.0f,
	.rotation    = 0.0f,
	.centered    = true,
	.color       = ROSE_COLOR_WHITE,
	.texture     = nullptr,
	.primitive   = ROSE_TRIANGLES,
};

constexpr static ROSE_Draw3D ROSE_DRAW3D_DEFAULT = {
	.position    = ROSE_VEC3_ZERO,
	.scale       = 1.0f,
	.orientation = ROSE_QUAT_IDENTITY,
	.color       = ROSE_COLOR_WHITE,
	.texture     = nullptr,
	.primitive   = ROSE_TRIANGLES,
};

constexpr static ROSE_Camera ROSE_CAMERA_DEFAULT = {
	.fov_degrees = 70.0f,
	.near_plane  = 0.1f,
	.far_plane   = 100.0f,
	.position    = ROSE_VEC3_ZERO,
	.orientation = ROSE_QUAT_IDENTITY,
};

void ROSE_Init(const char* title, unsigned width, unsigned height);
void ROSE_Quit(void);

              bool          ROSE_WindowVSync(bool vsync);
              void          ROSE_WindowFullscreen(bool fullscreen);
              void          ROSE_WindowResize(unsigned width, unsigned height);
              void          ROSE_WindowTitle(const char* title);
              void          ROSE_WindowIcon(const ROSE_Image* image);
[[nodiscard]] bool          ROSE_WindowMinimized(void);
[[nodiscard]] bool          ROSE_WindowIsOpen(void);
[[nodiscard]] float         ROSE_WindowFPS(void);
[[nodiscard]] float         ROSE_WindowFrameDelta(void);
[[nodiscard]] double        ROSE_WindowTime(void);
[[nodiscard]] ROSE_Vec2     ROSE_WindowSize(void);
              void          ROSE_WindowClearFrame(ROSE_Color color);
              void          ROSE_WindowRenderFrame(void);

[[nodiscard]] bool          ROSE_MousePressing(ROSE_MouseButton button);
[[nodiscard]] bool          ROSE_MousePressed(ROSE_MouseButton button);
[[nodiscard]] bool          ROSE_MouseReleased(ROSE_MouseButton button);
[[nodiscard]] float         ROSE_MouseScroll(void);
[[nodiscard]] ROSE_Vec2     ROSE_MousePosition(void);
[[nodiscard]] ROSE_Vec2     ROSE_MouseVelocity(void);
              void          ROSE_MouseCursorHide(void);
              void          ROSE_MouseCursorReveal(void);

[[nodiscard]] bool          ROSE_KeyboardPressing(ROSE_Scancode scancode);
[[nodiscard]] bool          ROSE_KeyboardPressed(ROSE_Scancode scancode);
[[nodiscard]] bool          ROSE_KeyboardReleased(ROSE_Scancode scancode);

[[nodiscard]] ROSE_Image*   ROSE_ImageCreate(unsigned width, unsigned height);
              void          ROSE_ImageDestroy(ROSE_Image* image);
[[nodiscard]] ROSE_Image*   ROSE_ImageLoadPNG(const char* path);
              void          ROSE_ImageSavePNG(const ROSE_Image* image, const char* path);
[[nodiscard]] ROSE_Color    ROSE_ImageGetPixel(const ROSE_Image* image, unsigned xpos, unsigned ypos);
              void          ROSE_ImageSetPixel(ROSE_Image* image, unsigned xpos, unsigned ypos, ROSE_Color color);
              void          ROSE_ImageFill(ROSE_Image* image, ROSE_Color color);
              void          ROSE_ImageResize(ROSE_Image* image, unsigned width, unsigned height);
              void          ROSE_ImageSize(const ROSE_Image* image, unsigned* out_width, unsigned* out_height);
[[nodiscard]] uint32_t*     ROSE_ImageCopyPixels(const ROSE_Image* image);
              void          ROSE_ImageFreePixels(void* pixels);

[[nodiscard]] ROSE_Texture* ROSE_TextureCreate(const ROSE_Image* image, ROSE_TextureOptions options);
              void          ROSE_TextureDestroy(ROSE_Texture* texture);
              void          ROSE_TextureUpdate(ROSE_Texture* texture, const ROSE_Image* image);

[[nodiscard]] ROSE_Shape*   ROSE_ShapeCreate(const ROSE_Vertex2D* vertices, unsigned count);
              void          ROSE_ShapeDestroy(ROSE_Shape* shape);
              void          ROSE_ShapeUpdate(ROSE_Shape* shape, const ROSE_Vertex2D* vertices, unsigned count);
              void          ROSE_ShapeDraw(const ROSE_Shape* shape, ROSE_Draw2D draw);

[[nodiscard]] ROSE_Sprite*  ROSE_SpriteCreate(ROSE_Texture* texture);
              void          ROSE_SpriteDestroy(ROSE_Sprite* sprite);
              void          ROSE_SpriteRegion(ROSE_Sprite* sprite, unsigned xpos, unsigned ypos, unsigned width, unsigned height);
              void          ROSE_SpriteSize(const ROSE_Sprite* sprite, unsigned* out_width, unsigned* out_height);
              void          ROSE_SpriteDraw(const ROSE_Sprite* sprite, ROSE_Draw2D draw);

[[nodiscard]] ROSE_Font*    ROSE_FontCreate(const char* path, unsigned size);
              void          ROSE_FontDestroy(ROSE_Font* font);

[[nodiscard]] ROSE_Text*    ROSE_TextCreate(ROSE_Font* font, const char* format, ...) ROSE__PRINTF(2, 3);
              void          ROSE_TextDestroy(ROSE_Text* text);
              void          ROSE_TextUpdate(ROSE_Text* text, const char* format, ...) ROSE__PRINTF(2, 3);
              void          ROSE_TextSize(const ROSE_Text* text, unsigned* out_width, unsigned* out_height);
              void          ROSE_TextDraw(const ROSE_Text* text, ROSE_Draw2D draw);

[[nodiscard]] ROSE_Mesh*    ROSE_MeshCreate(const ROSE_Vertex3D* vertices, unsigned count);
              void          ROSE_MeshDestroy(ROSE_Mesh* mesh);
              void          ROSE_MeshUpdate(ROSE_Mesh* mesh, const ROSE_Vertex3D* vertices, unsigned count);
              void          ROSE_MeshDraw(const ROSE_Mesh* mesh, ROSE_Draw3D draw, ROSE_Camera camera);

#ifndef ROSE_INTERNAL_HEADER_GUARD
void ROSE__DebugCallSite(const char* file, int line);
#ifdef ROSE_DEBUG
#define ROSE__CALL(FUNCTION, ...) \
(ROSE__DebugCallSite(__FILE_NAME__, __LINE__), FUNCTION(__VA_ARGS__))
#define ROSE_ImageCreate(...)   ROSE__CALL(ROSE_ImageCreate, __VA_ARGS__)
#define ROSE_ImageLoadPNG(...)  ROSE__CALL(ROSE_ImageLoadPNG, __VA_ARGS__)
#define ROSE_ImageSavePNG(...)  ROSE__CALL(ROSE_ImageSavePNG, __VA_ARGS__)
#define ROSE_TextureCreate(...) ROSE__CALL(ROSE_TextureCreate, __VA_ARGS__)
#define ROSE_ShapeCreate(...)   ROSE__CALL(ROSE_ShapeCreate, __VA_ARGS__)
#define ROSE_SpriteCreate(...)  ROSE__CALL(ROSE_SpriteCreate, __VA_ARGS__)
#define ROSE_FontCreate(...)    ROSE__CALL(ROSE_FontCreate, __VA_ARGS__)
#define ROSE_TextCreate(...)    ROSE__CALL(ROSE_TextCreate, __VA_ARGS__)
#define ROSE_MeshCreate(...)    ROSE__CALL(ROSE_MeshCreate, __VA_ARGS__)
#endif
#endif

#endif /* ROSE_ROSE_HEADER_GUARD */

