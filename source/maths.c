
/*
 *   Source [maths.c]
 */

#include "maths.h"
#include <math.h>

constexpr static float MATHS_LENGTH_MINIMUM = 1e-8f;

/*
 *   API
 */

uint32_t MATHS_ColorPixel(const MATHS_Color color)
{
	const uint32_t red = (uint32_t)(MATHS_Clamp(color.r, 0.0f, 1.0f) * 255.0f + 0.5f);
	const uint32_t green = (uint32_t)(MATHS_Clamp(color.g, 0.0f, 1.0f) * 255.0f + 0.5f);
	const uint32_t blue = (uint32_t)(MATHS_Clamp(color.b, 0.0f, 1.0f) * 255.0f + 0.5f);
	const uint32_t alpha = (uint32_t)(MATHS_Clamp(color.a, 0.0f, 1.0f) * 255.0f + 0.5f);
	return red | green << 8 | blue << 16 | alpha << 24;
}

MATHS_Color MATHS_PixelColor(const uint32_t pixel)
{
	return MATHS_COLOR_RGBA(pixel & 0xFFu, pixel >> 8 & 0xFFu, pixel >> 16 & 0xFFu, pixel >> 24);
}

bool MATHS_ColorSame(const MATHS_Color a, const MATHS_Color b)
{
	return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}

MATHS_Color MATHS_ColorLerp(const MATHS_Color from, const MATHS_Color to, const float t)
{
	return (MATHS_Color) {
		.r = MATHS_Lerp(from.r, to.r, t),
		.g = MATHS_Lerp(from.g, to.g, t),
		.b = MATHS_Lerp(from.b, to.b, t),
		.a = MATHS_Lerp(from.a, to.a, t),
	};
}

float MATHS_Clamp(const float value, const float minimum, const float maximum)
{
	return (value < minimum) ? minimum : (value > maximum) ? maximum : value;
}

float MATHS_Lerp(const float from, const float to, const float t)
{
	return from + (to - from) * t;
}

MATHS_Vec2 MATHS_Vec2Add(const MATHS_Vec2 a, const MATHS_Vec2 b)
{
	return (MATHS_Vec2) { .x = a.x + b.x, .y = a.y + b.y };
}

MATHS_Vec2 MATHS_Vec2Sub(const MATHS_Vec2 a, const MATHS_Vec2 b)
{
	return (MATHS_Vec2) { .x = a.x - b.x, .y = a.y - b.y };
}

MATHS_Vec2 MATHS_Vec2Scale(const MATHS_Vec2 vec, const float scale)
{
	return (MATHS_Vec2) { .x = vec.x * scale, .y = vec.y * scale };
}

MATHS_Vec2 MATHS_Vec2Lerp(const MATHS_Vec2 from, const MATHS_Vec2 to, const float t)
{
	return (MATHS_Vec2) { .x = MATHS_Lerp(from.x, to.x, t), .y = MATHS_Lerp(from.y, to.y, t) };
}

float MATHS_Vec2Dot(const MATHS_Vec2 a, const MATHS_Vec2 b)
{
	return a.x * b.x + a.y * b.y;
}

float MATHS_Vec2Distance(const MATHS_Vec2 a, const MATHS_Vec2 b)
{
	const MATHS_Vec2 between = MATHS_Vec2Sub(a, b);
	return sqrtf(MATHS_Vec2Dot(between, between));
}

MATHS_Vec2 MATHS_Vec2Normalize(const MATHS_Vec2 vec)
{
	const float length = sqrtf(MATHS_Vec2Dot(vec, vec));
	return MATHS_Vec2Scale(vec, (length < MATHS_LENGTH_MINIMUM) ? 0.0f : (1.0f / length));
}

