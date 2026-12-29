
/*
 *   Header [settings.h]
 */

#ifndef SETTINGS_HEADER_GUARD
#define SETTINGS_HEADER_GUARD

#include "gui.h"
#include <stdint.h>

typedef enum : uint32_t {
	SETTINGS_PROVINCES,
	SETTINGS_COUNTRIES,
	SETTINGS_PEOPLE,
} SETTINGS_Mode;

typedef struct {
	const char* path;
	bool is_unsaved;
	SETTINGS_Mode mode;
	float zoom_minimum;
	float zoom_maximum;
	MATHS_Color ocean;
	float texture_size;
	float texture_strength;
	float country_tint;
	float province_borders;
	float country_borders;
	float selected_borders;
	bool has_names;
	float names_size;
	float names_smallest;
	float names_zoom;
	bool has_outlines;
	float outline_thickness;
	bool has_stars;
	float stars_size;
	float stars_zoom;
} SETTINGS;

extern SETTINGS settings;

              void SETTINGS_Load(const char* path);
              void SETTINGS_Save(void);
[[nodiscard]] bool SETTINGS_Update(GUI* gui);

#endif /* SETTINGS_HEADER_GUARD */

