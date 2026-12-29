
/*
 *   Header [maths.h]
 */

#ifndef MATHS_HEADER_GUARD
#define MATHS_HEADER_GUARD

#include <stdint.h>

#define MATHS_COLOR_RGBA(red, green, blue, alpha) ((MATHS_Color) { \
	.r = (float)(red) / 255.0f, \
	.g = (float)(green) / 255.0f, \
	.b = (float)(blue) / 255.0f, \
	.a = (float)(alpha) / 255.0f })

typedef struct {
	float x;
	float y;
} MATHS_Vec2;

typedef struct {
	float r;
	float g;
	float b;
	float a;
} MATHS_Color;

constexpr static MATHS_Color MATHS_COLOR_WHITE = { .r = 1.0f, .g = 1.0f, .b = 1.0f, .a = 1.0f };
constexpr static MATHS_Color MATHS_COLOR_BLACK = { .r = 0.0f, .g = 0.0f, .b = 0.0f, .a = 1.0f };
constexpr static MATHS_Color MATHS_COLOR_RED = { .r = 1.0f, .g = 0.0f, .b = 0.0f, .a = 1.0f };
constexpr static MATHS_Color MATHS_COLOR_CLEAR = { .r = 1.0f, .g = 1.0f, .b = 1.0f, .a = 0.0f };

[[nodiscard]] uint32_t    MATHS_ColorPixel(MATHS_Color color);
[[nodiscard]] MATHS_Color MATHS_PixelColor(uint32_t pixel);
[[nodiscard]] bool        MATHS_ColorSame(MATHS_Color a, MATHS_Color b);
[[nodiscard]] MATHS_Color MATHS_ColorLerp(MATHS_Color from, MATHS_Color to, float t);
[[nodiscard]] float       MATHS_Clamp(float value, float minimum, float maximum);
[[nodiscard]] float       MATHS_Lerp(float from, float to, float t);
[[nodiscard]] MATHS_Vec2  MATHS_Vec2Add(MATHS_Vec2 a, MATHS_Vec2 b);
[[nodiscard]] MATHS_Vec2  MATHS_Vec2Sub(MATHS_Vec2 a, MATHS_Vec2 b);
[[nodiscard]] MATHS_Vec2  MATHS_Vec2Scale(MATHS_Vec2 vec, float scale);
[[nodiscard]] MATHS_Vec2  MATHS_Vec2Lerp(MATHS_Vec2 from, MATHS_Vec2 to, float t);
[[nodiscard]] float       MATHS_Vec2Dot(MATHS_Vec2 a, MATHS_Vec2 b);
[[nodiscard]] float       MATHS_Vec2Distance(MATHS_Vec2 a, MATHS_Vec2 b);
[[nodiscard]] MATHS_Vec2  MATHS_Vec2Normalize(MATHS_Vec2 vec);

#endif /* MATHS_HEADER_GUARD */

