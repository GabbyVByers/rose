
/*
 *   Header [input.h]
 */

#ifndef INPUT_HEADER_GUARD
#define INPUT_HEADER_GUARD

#include "maths.h"
#include <SDL3/SDL.h>
#include <stdint.h>

constexpr static uint32_t INPUT_TYPED_MAXIMUM = 64u;

typedef struct {
	SDL_Keycode key;
	bool is_control;
	bool is_shift;
	char text[32];
} INPUT_Typed;

typedef struct {
	bool is_closed;
	MATHS_Vec2 mouse;
	MATHS_Vec2 mouse_moved;
	float wheel;
	SDL_MouseButtonFlags buttons_held;
	SDL_MouseButtonFlags buttons_pressed;
	SDL_Keymod modifiers;
	bool keys_pressed[SDL_SCANCODE_COUNT];
	struct { INPUT_Typed array[INPUT_TYPED_MAXIMUM]; uint32_t count; } typed;
	struct { uint64_t since; uint32_t frames; float rate; } fps;
} INPUT;

extern INPUT input;

void INPUT_Update(void);

#endif /* INPUT_HEADER_GUARD */

