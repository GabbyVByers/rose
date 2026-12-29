
/*
 *   Source [settings.c]
 */

#include "settings.h"
#include "input.h"
#include "json.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

constexpr static size_t SETTINGS_MESSAGE_SIZE = 1024u;

constexpr static JSON_Field settings_fields[] = {
	JSON_FIELD(SETTINGS, zoom_minimum),
	JSON_FIELD(SETTINGS, zoom_maximum),
	JSON_FIELD(SETTINGS, ocean),
	JSON_FIELD(SETTINGS, texture_size),
	JSON_FIELD(SETTINGS, texture_strength),
	JSON_FIELD(SETTINGS, country_tint),
	JSON_FIELD(SETTINGS, province_borders),
	JSON_FIELD(SETTINGS, country_borders),
	JSON_FIELD(SETTINGS, selected_borders),
	JSON_FIELD(SETTINGS, has_names),
	JSON_FIELD(SETTINGS, names_size),
	JSON_FIELD(SETTINGS, names_smallest),
	JSON_FIELD(SETTINGS, names_zoom),
	JSON_FIELD(SETTINGS, has_outlines),
	JSON_FIELD(SETTINGS, outline_thickness),
	JSON_FIELD(SETTINGS, has_stars),
	JSON_FIELD(SETTINGS, stars_size),
	JSON_FIELD(SETTINGS, stars_zoom),
};

SETTINGS settings = {
	.mode = SETTINGS_COUNTRIES,
	.zoom_minimum = 0.25f,
	.zoom_maximum = 32.0f,
	.ocean = { .r = 0.0f, .g = 0.0f, .b = 100.0f / 255.0f, .a = 1.0f },
	.texture_size = 200.0f,
	.texture_strength = 100.0f,
	.country_tint = 80.0f,
	.province_borders = 1.0f,
	.country_borders = 2.5f,
	.selected_borders = 2.0f,
	.has_names = true,
	.names_size = 1.0f,
	.names_smallest = 1.3f,
	.names_zoom = 2.5f,
	.has_outlines = true,
	.outline_thickness = 1.8f,
	.has_stars = true,
	.stars_size = 24.0f,
	.stars_zoom = 2.5f,
};

/*
 *   API
 */

void SETTINGS_Load(const char* const path)
{
	char message[SETTINGS_MESSAGE_SIZE] = { 0 };
	JSON* json = nullptr;
	settings.path = path;
	
	if (!SDL_GetPathInfo(path, nullptr)) {
		return;
	}
	
	json = JSON_Load(path, message, sizeof(message));
	
	if (json == nullptr) {
		fprintf(stderr, "%s\n", message);
		exit(EXIT_FAILURE);
	}
	
	JSON_ReadFields(json, settings_fields, SDL_arraysize(settings_fields), &settings);
	free(json);
}

void SETTINGS_Save(void)
{
	JSON_Writer writer = { .count = 0 };
	
	if (!settings.is_unsaved) {
		return;
	}
	
	JSON_Begin(&writer, nullptr, '{');
	JSON_WriteFields(&writer, settings_fields, SDL_arraysize(settings_fields), &settings);
	JSON_End(&writer, '}');
	settings.is_unsaved = false;
	
	if (!SDL_SaveFile(settings.path, writer.array, writer.count)) {
		fprintf(stderr, "Couldn't write %s: %s\n", settings.path, SDL_GetError());
	}
	
	free(writer.array);
}

bool SETTINGS_Update(GUI* const gui)
{
	SETTINGS before = { .path = nullptr };
	bool is_leaving = false;
	memcpy(&before, &settings, sizeof(before));
	GUI_ScreenBegin(gui, "Settings");
	GUI_Title(gui, "Camera");
	GUI_Slider(gui, "Zoom out limit", &settings.zoom_minimum, 0.05f, 2.0f, 0.05f);
	GUI_Slider(gui, "Zoom in limit", &settings.zoom_maximum, 2.0f, 64.0f, 1.0f);
	GUI_Title(gui, "Map");
	GUI_Color(gui, "Ocean", &settings.ocean);
	GUI_Slider(gui, "Texture size, %", &settings.texture_size, 25.0f, 400.0f, 5.0f);
	GUI_Slider(gui, "Texture strength, %", &settings.texture_strength, 0.0f, 200.0f, 1.0f);
	GUI_Slider(gui, "Country tint, %", &settings.country_tint, 0.0f, 100.0f, 1.0f);
	GUI_Slider(gui, "Province borders, pixels", &settings.province_borders, 0.0f, 10.0f, 0.1f);
	GUI_Slider(gui, "Country borders, pixels", &settings.country_borders, 0.0f, 10.0f, 0.1f);
	GUI_Slider(gui, "Selected border, added pixels", &settings.selected_borders, 0.0f, 10.0f, 0.1f);
	GUI_Title(gui, "Country names");
	GUI_Checkbox(gui, "Show names", &settings.has_names);
	GUI_Slider(gui, "Size", &settings.names_size, 0.25f, 4.0f, 0.05f);
	GUI_Slider(gui, "Hide names smaller than", &settings.names_smallest, 0.0f, 20.0f, 0.1f);
	GUI_Slider(gui, "Hide past zoom", &settings.names_zoom, 0.2f, 64.0f, 0.1f);
	GUI_Checkbox(gui, "White outline", &settings.has_outlines);
	GUI_Slider(gui, "Outline thickness", &settings.outline_thickness, 0.0f, 10.0f, 0.1f);
	GUI_Title(gui, "Capitals");
	GUI_Checkbox(gui, "Show stars", &settings.has_stars);
	GUI_Slider(gui, "Size, pixels", &settings.stars_size, 8.0f, 96.0f, 1.0f);
	GUI_Slider(gui, "Show past zoom", &settings.stars_zoom, 0.2f, 64.0f, 0.1f);
	GUI_Title(gui, "");
	is_leaving = GUI_Button(gui, "Back [Escape]");
	settings.is_unsaved = settings.is_unsaved || memcmp(&before, &settings, sizeof(before)) != 0;
	
	if ((input.buttons_held & SDL_BUTTON_LMASK) == 0) {
		SETTINGS_Save();
	}
	
	return !is_leaving;
}

