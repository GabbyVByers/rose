
/*
 *   Source [main.c]
 */

#include "editor.h"
#include "gpu.h"
#include "gui.h"
#include "input.h"
#include "scenario.h"
#include "settings.h"
#include "view.h"

constexpr static MATHS_Color MAIN_COLOR = { .r = 0.06f, .g = 0.06f, .b = 0.06f, .a = 1.0f };

typedef enum {
	MAIN_CAMPAIGN,
	MAIN_EDITOR,
	MAIN_SETTINGS,
	MAIN_MENU,
} main_screen;

int main(void)
{
	static const char* const labels[MAIN_MENU] = { [MAIN_CAMPAIGN] = "Campaign", [MAIN_EDITOR] = "Editor", [MAIN_SETTINGS] = "Settings" };
	const char* folder = GAME_FOLDER "/assets/scenarios/1836";
	main_screen screen = MAIN_MENU;
	SCENARIO* scenario = nullptr;
	VIEW* view = nullptr;
	EDITOR* editor = nullptr;
	
	SDL_Init(SDL_INIT_VIDEO);
	SDL_Window* window = SDL_CreateWindow("My Window", 1920, 1080, SDL_WINDOW_RESIZABLE);
	GPU* gpu = GPU_Create(window);
	GUI* gui = GUI_Create(gpu, window, GAME_FOLDER "/assets/fonts/JetBrainsMono-Regular.ttf");
	SETTINGS_Load(GAME_FOLDER "/assets/settings.json");
	
	while (!input.is_closed) {
		const bool has_map = screen == MAIN_CAMPAIGN || screen == MAIN_EDITOR;
		
		if (has_map && scenario == nullptr) {
			scenario = SCENARIO_Create(gpu, folder);
			view = VIEW_Create(gpu, GAME_FOLDER "/assets/fonts/Lexend-Bold.ttf");
			SDL_PumpEvents();
			SDL_FlushEvent(SDL_EVENT_MOUSE_BUTTON_DOWN);
		}
		
		if (screen == MAIN_EDITOR && editor == nullptr) {
			editor = EDITOR_Create(gpu, gui, scenario, (EDITOR_Options) { .folder = folder, .copies = GAME_FOLDER "/saves" });
		}
		
		GPU_FrameBegin(gpu, has_map ? settings.ocean : MAIN_COLOR);
		INPUT_Update();
		GUI_Begin(gui);
		
		if (has_map) {
			const bool is_leaving = input.keys_pressed[SDL_SCANCODE_ESCAPE] && input.buttons_held == 0 && !GUI_HasKeyboard(gui);
			VIEW_ShowWindow(view, gui, scenario->map);
			
			if (screen == MAIN_EDITOR) {
				EDITOR_Update(editor);
			}
			
			else {
				const bool has_mouse = !GUI_HasMouse(gui);
				MAP_Update(scenario->map, has_mouse);
				
				if (has_mouse && (input.buttons_pressed & SDL_BUTTON_LMASK) != 0) {
					scenario->selected = MAP_ProvinceAt(scenario->map, input.mouse);
				}
			}
			
			VIEW_Update(scenario);
			VIEW_Draw(view, scenario);
			
			if (screen == MAIN_EDITOR) {
				EDITOR_Draw(editor);
			}
			
			screen = is_leaving ? MAIN_MENU : screen;
		}
		
		else if (screen == MAIN_SETTINGS) {
			screen = SETTINGS_Update(gui) ? MAIN_SETTINGS : MAIN_MENU;
		}
		
		else {
			screen = (main_screen)GUI_Menu(gui, labels, MAIN_MENU);
		}
		
		GUI_Draw(gui);
		GPU_FrameEnd(gpu);
	}
	
	SETTINGS_Save();
	EDITOR_Destroy(editor);
	VIEW_Destroy(view);
	SCENARIO_Destroy(scenario);
	GUI_Destroy(gui);
	GPU_Destroy(gpu);
	SDL_DestroyWindow(window);
	SDL_Quit();
}

