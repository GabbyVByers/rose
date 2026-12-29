
/*
 *   Source [input.c]
 */

#include "input.h"
#include <stdio.h>
#include <string.h>

constexpr static uint64_t INPUT_FPS_INTERVAL = SDL_NS_PER_SECOND / 2u;

INPUT input = { .is_closed = false };

static void input_read(const SDL_Event*);
static void input_count_frame(void);

/*
 *   API
 */

void INPUT_Update(void)
{
	SDL_Event event = { .type = SDL_EVENT_FIRST };
	input.mouse_moved = (MATHS_Vec2) { .x = 0.0f };
	input.wheel = 0.0f;
	input.buttons_pressed = 0;
	input.typed.count = 0;
	memset(input.keys_pressed, 0, sizeof(input.keys_pressed));
	
	while (input.typed.count < INPUT_TYPED_MAXIMUM && SDL_PollEvent(&event)) {
		input_read(&event);
	}
	
	input.buttons_held = SDL_GetMouseState(&input.mouse.x, &input.mouse.y);
	input.modifiers = SDL_GetModState();
	input_count_frame();
}

/*
 *   Internal
 */

static void input_read(const SDL_Event* const event)
{
	INPUT_Typed* const typed = &input.typed.array[input.typed.count];
	
	switch (event->type) {
		case (SDL_EVENT_QUIT):
		case (SDL_EVENT_WINDOW_CLOSE_REQUESTED): {
			input.is_closed = true;
		} break;
		
		case (SDL_EVENT_KEY_DOWN): {
			input.keys_pressed[event->key.scancode] |= !event->key.repeat;
			input.typed.count++;
			*typed = (INPUT_Typed) {
				.key = event->key.key,
				.is_control = (event->key.mod & SDL_KMOD_CTRL) != 0,
				.is_shift = (event->key.mod & SDL_KMOD_SHIFT) != 0,
			};
		} break;
		
		case (SDL_EVENT_TEXT_INPUT): {
			input.typed.count++;
			*typed = (INPUT_Typed) { .key = SDLK_UNKNOWN };
			snprintf(typed->text, sizeof(typed->text), "%s", event->text.text);
		} break;
		
		case (SDL_EVENT_MOUSE_BUTTON_DOWN): {
			input.buttons_pressed |= SDL_BUTTON_MASK(event->button.button);
		} break;
		
		case (SDL_EVENT_MOUSE_WHEEL): {
			input.wheel += (event->wheel.direction == SDL_MOUSEWHEEL_FLIPPED) ? -event->wheel.y : event->wheel.y;
		} break;
		
		case (SDL_EVENT_MOUSE_MOTION): {
			input.mouse_moved = MATHS_Vec2Add(input.mouse_moved, (MATHS_Vec2) { .x = event->motion.xrel, .y = event->motion.yrel });
		} break;
		
		default: break;
	}
}

static void input_count_frame(void)
{
	const uint64_t now = SDL_GetTicksNS();
	const uint64_t passed = now - input.fps.since;
	input.fps.frames++;
	
	if (passed >= INPUT_FPS_INTERVAL) {
		input.fps.rate = (float)((double)input.fps.frames * (double)SDL_NS_PER_SECOND / (double)passed);
		input.fps.since = now;
		input.fps.frames = 0;
	}
}

