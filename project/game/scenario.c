
/*
 *   Source [scenario.c]
 */

#include "scenario.h"
#include "png.h"
#include <SDL3/SDL.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static constexpr uint32_t SCENARIO_COLOR_OCEAN = 0xFF640000u;
static constexpr uint32_t SCENARIO_INITIAL_CAPACITY = 64u;
static constexpr uint32_t SCENARIO_PROVINCES_PER_LINE = 12u;
static constexpr uint32_t SCENARIO_TARGET_MAXIMUM = 4u;
static constexpr size_t SCENARIO_PATH_SIZE = 1024u;
static constexpr size_t SCENARIO_MESSAGE_SIZE = 4096u;

typedef struct {
	char* array;
	size_t count;
	size_t capacity;
} scenario_text;

typedef struct {
	char provinces[SCENARIO_PATH_SIZE];
	char countries[SCENARIO_PATH_SIZE];
} scenario_target;

struct SCENARIO_Save {
	SDL_Thread* thread;
	SDL_AtomicInt done;
	uint32_t width;
	uint32_t height;
	uint32_t* pixels;
	scenario_text countries;
	scenario_target targets[SCENARIO_TARGET_MAXIMUM];
	uint32_t target_count;
	bool succeeded;
	char message[SCENARIO_MESSAGE_SIZE];
};

static void* scenario_allocated(void*);
static void scenario_full_path(char*, size_t, const char*, const char*);
static uint32_t* scenario_load_image(const char*, uint32_t*, uint32_t*, char*, size_t);
static bool scenario_load_density(SCENARIO*, const char*, char*, size_t);
static uint16_t scenario_density(uint32_t);
static uint64_t scenario_weight(uint16_t);
static void scenario_weigh_provinces(SCENARIO*);
static uint32_t scenario_read_countries(WORLD*, const MAP*, char*, char*);
static uint32_t scenario_claim(WORLD*, const MAP*, uint32_t, const char*);
static void scenario_write_countries(const SCENARIO*, scenario_text*);
static int scenario_compare_colors(const void*, const void*);
static void scenario_append(scenario_text*, const char*, ...) __attribute__((format(gnu_printf, 2, 3)));
static int scenario_save_thread(void*);
static bool scenario_save_files(SCENARIO_Save*);
static bool scenario_save_image(SCENARIO_Save*, const char*);
static bool scenario_create_folder(const char*);

/*
 *   API
 */

SCENARIO* SCENARIO_Create(ENGINE* const engine, const SCENARIO_Paths paths)
{
	SCENARIO* const scenario = (SCENARIO*)scenario_allocated(calloc(1, sizeof(*scenario)));
	char message[SCENARIO_MESSAGE_SIZE] = { 0 };
	bool loaded = false;
	scenario->engine = engine;
	loaded = SCENARIO_Load(scenario, paths, message, sizeof(message));
	
	if (message[0] != '\0') {
		fprintf(stderr, "%s\n", message);
	}
	
	if (!loaded) {
		exit(EXIT_FAILURE);
	}
	
	return scenario;
}

void SCENARIO_Destroy(SCENARIO* const scenario)
{
	if (scenario == nullptr) {
		return;
	}
	
	WORLD_Destroy(scenario->world);
	MAP_Destroy(scenario->map);
	free(scenario->notes);
	free(scenario->density_at);
	free(scenario->weights.array);
	free(scenario);
}

bool SCENARIO_Load(SCENARIO* const scenario, const SCENARIO_Paths paths, char* const out_message, const size_t message_size)
{
	char path[SCENARIO_PATH_SIZE] = { 0 };
	uint32_t width = 0, height = 0, old_width = 0, old_height = 0, unknown = 0;
	uint32_t* const pixels = scenario_load_image(paths.provinces, &width, &height, out_message, message_size);
	char* text = nullptr;
	char* notes = nullptr;
	size_t text_size = 0;
	MAP* map = nullptr;
	
	if (pixels == nullptr) {
		return false;
	}
	
	if (scenario->map != nullptr) {
		MAP_Size(scenario->map, &old_width, &old_height);
		
		if (width != old_width || height != old_height) {
			snprintf(out_message, message_size, "%s is %ux%u, but this map is %ux%u", paths.provinces, width, height, old_width, old_height);
			png_free(pixels);
			return false;
		}
	}
	
	scenario_full_path(path, sizeof(path), paths.countries, "");
	text = (char*)SDL_LoadFile(path, &text_size);
	
	if (text == nullptr) {
		snprintf(out_message, message_size, "%s: %s", paths.countries, SDL_GetError());
		png_free(pixels);
		return false;
	}
	
	map = MAP_Create(scenario->engine, pixels, width, height);
	png_free(pixels);
	
	if (scenario->map != nullptr) {
		const ENGINE_Vec2 middle = MAP_FromScreen(scenario->map, ENGINE_Vec2Scale(ENGINE_WindowSize(scenario->engine), 0.5f));
		MAP_Focus(map, middle, MAP_Zoom(scenario->map));
	}
	
	WORLD_Destroy(scenario->world);
	MAP_Destroy(scenario->map);
	free(scenario->notes);
	notes = (char*)scenario_allocated(calloc(text_size + 1u, 1u));
	scenario->map = map;
	scenario->world = WORLD_Create(MAP_ProvinceCount(map));
	scenario->notes = notes;
	unknown = scenario_read_countries(scenario->world, map, text, notes);
	SDL_free(text);
	
	if (unknown > 0) {
		snprintf(out_message, message_size, "%u provinces in %s are not on the map", unknown, paths.countries);
	}
	
	if (paths.population != nullptr && !scenario_load_density(scenario, paths.population, out_message, message_size)) {
		return false;
	}
	
	scenario_weigh_provinces(scenario);
	SCENARIO_Refresh(scenario);
	return true;
}

void SCENARIO_Refresh(SCENARIO* const scenario)
{
	MAP_Refresh(scenario->map);
	
	if (scenario->population_changed) {
		WORLD_DistributePopulation(scenario->world, WORLD_POPULATION_1836, scenario->weights.array);
		scenario->population_changed = false;
	}
}

void SCENARIO_Paint(SCENARIO* const scenario, const uint32_t x, const uint32_t y, const uint32_t province)
{
	const uint32_t before = MAP_ProvinceAtPixel(scenario->map, x, y);
	uint32_t width = 0, height = 0;
	uint64_t weight = 0;
	
	if (before == province) {
		return;
	}
	
	MAP_Size(scenario->map, &width, &height);
	weight = (scenario->density_at != nullptr) ? scenario_weight(scenario->density_at[(size_t)y * (size_t)width + (size_t)x]) : 0u;
	scenario->population_changed = true;
	
	if (before != MAP_NONE) {
		scenario->weights.array[before] -= weight;
	}
	
	if (province != MAP_NONE) {
		scenario->weights.array[province] += weight;
	}
	
	MAP_Paint(scenario->map, x, y, province);
}

uint32_t SCENARIO_ProvinceCreate(SCENARIO* const scenario)
{
	const uint32_t province = MAP_ProvinceCreate(scenario->map);
	(void)WORLD_ProvinceCreate(scenario->world, (WORLD_Province) { .owner = WORLD_NONE });
	
	if (scenario->weights.count == scenario->weights.capacity) {
		scenario->weights.capacity = scenario->weights.capacity * 2u + SCENARIO_INITIAL_CAPACITY;
		scenario->weights.array = (uint64_t*)scenario_allocated(realloc(scenario->weights.array, scenario->weights.capacity * sizeof(uint64_t)));
	}
	
	scenario->weights.array[scenario->weights.count] = 0;
	scenario->weights.count++;
	return province;
}

SCENARIO_Save* SCENARIO_SaveStart(const SCENARIO* const scenario, const SCENARIO_Paths* const targets, const uint32_t target_count)
{
	SCENARIO_Save* const save = (SCENARIO_Save*)scenario_allocated(calloc(1, sizeof(*save)));
	uint32_t i = 0;
	MAP_Size(scenario->map, &save->width, &save->height);
	save->pixels = (uint32_t*)scenario_allocated(malloc((size_t)save->width * (size_t)save->height * sizeof(uint32_t)));
	MAP_ReadPixels(scenario->map, save->pixels);
	scenario_write_countries(scenario, &save->countries);
	
	for (i = 0; i < target_count && i < SCENARIO_TARGET_MAXIMUM; i++) {
		scenario_full_path(save->targets[i].provinces, SCENARIO_PATH_SIZE, targets[i].provinces, "");
		scenario_full_path(save->targets[i].countries, SCENARIO_PATH_SIZE, targets[i].countries, "");
		save->target_count++;
	}
	
	save->thread = SDL_CreateThread(scenario_save_thread, "save", save);
	
	if (save->thread == nullptr) {
		(void)scenario_save_thread(save);
	}
	
	return save;
}

bool SCENARIO_SaveIsDone(const SCENARIO_Save* const save)
{
	return SDL_GetAtomicInt((SDL_AtomicInt*)&save->done) != 0;
}

bool SCENARIO_SaveFinish(SCENARIO_Save* const save, char* const out_message, const size_t message_size)
{
	bool succeeded = false;
	SDL_WaitThread(save->thread, nullptr);
	succeeded = save->succeeded;
	snprintf(out_message, message_size, "%s", save->message);
	free(save->pixels);
	free(save->countries.array);
	free(save);
	return succeeded;
}

/*
 *   Internal
 */

static void* scenario_allocated(void* const memory)
{
	if (memory == nullptr) {
		fputs("out of memory\n", stderr);
		exit(EXIT_FAILURE);
	}
	
	return memory;
}

static void scenario_full_path(char* const out_path, const size_t size, const char* const path, const char* const ending)
{
	const bool is_absolute = path[0] == '/' || path[0] == '\\' || (path[0] != '\0' && path[1] == ':');
	snprintf(out_path, size, "%s%s%s", is_absolute ? "" : SDL_GetBasePath(), path, ending);
}

static uint32_t* scenario_load_image(const char* const path, uint32_t* const out_width, uint32_t* const out_height,
	char* const out_message, const size_t message_size)
{
	char full_path[SCENARIO_PATH_SIZE] = { 0 };
	uint32_t* pixels = nullptr;
	int status = PNG_SUCCESS;
	scenario_full_path(full_path, sizeof(full_path), path, "");
	status = png_decode(full_path, out_width, out_height, &pixels);
	
	if (status != PNG_SUCCESS) {
		snprintf(out_message, message_size, "%s: %s", path, png_error(status));
		return nullptr;
	}
	
	return pixels;
}

static bool scenario_load_density(SCENARIO* const scenario, const char* const path, char* const out_message, const size_t message_size)
{
	uint32_t width = 0, height = 0, map_width = 0, map_height = 0;
	uint32_t* const pixels = scenario_load_image(path, &width, &height, out_message, message_size);
	const size_t pixel_count = (size_t)width * (size_t)height;
	size_t i = 0;
	
	if (pixels == nullptr) {
		return false;
	}
	
	MAP_Size(scenario->map, &map_width, &map_height);
	
	if (width != map_width || height != map_height) {
		snprintf(out_message, message_size, "%s must be the same size as the map", path);
		png_free(pixels);
		return false;
	}
	
	free(scenario->density_at);
	scenario->density_at = (uint16_t*)scenario_allocated(malloc(pixel_count * sizeof(uint16_t)));
	
	for (i = 0; i < pixel_count; i++) {
		scenario->density_at[i] = scenario_density(pixels[i]);
	}
	
	png_free(pixels);
	return true;
}

static uint16_t scenario_density(const uint32_t pixel)
{
	return (pixel == SCENARIO_COLOR_OCEAN) ? 0u : (uint16_t)((255u - (pixel & 0xFFu)) + (255u - (pixel >> 8 & 0xFFu)));
}

static uint64_t scenario_weight(const uint16_t density)
{
	return (uint64_t)density * (uint64_t)density * (uint64_t)density;
}

static void scenario_weigh_provinces(SCENARIO* const scenario)
{
	const uint32_t count = MAP_ProvinceCount(scenario->map);
	uint32_t width = 0, height = 0, x = 0, y = 0;
	MAP_Size(scenario->map, &width, &height);
	free(scenario->weights.array);
	scenario->weights.array = (uint64_t*)scenario_allocated(calloc((size_t)count + 1u, sizeof(uint64_t)));
	scenario->weights.count = count;
	scenario->weights.capacity = count + 1u;
	scenario->population_changed = true;
	
	for (y = 0; y < height && scenario->density_at != nullptr; y++) {
		for (x = 0; x < width; x++) {
			const uint32_t province = MAP_ProvinceAtPixel(scenario->map, x, y);
			
			if (province != MAP_NONE) {
				scenario->weights.array[province] += scenario_weight(scenario->density_at[(size_t)y * (size_t)width + (size_t)x]);
			}
		}
	}
}

static uint32_t scenario_read_countries(WORLD* const world, const MAP* const map, char* const text, char* const out_notes)
{
	uint32_t country = WORLD_NONE, unknown = 0;
	size_t notes_size = 0;
	char* line = strtok(text, "\r\n");
	
	while (line != nullptr) {
		unsigned red = 0, green = 0, blue = 0;
		WORLD_Country entry = { .color = ENGINE_COLOR_BLACK };
		
		if (line[0] == '#' && country == WORLD_NONE) {
			const size_t length = strlen(line);
			memcpy(&out_notes[notes_size], line, length);
			out_notes[notes_size + length] = '\n';
			notes_size += length + 1u;
		}
		
		else if (sscanf(line, "country %2x%2x%2x %63[^\n]", &red, &green, &blue, entry.name) == 4) {
			entry.color = ENGINE_COLOR_RGBA(red, green, blue, 255);
			country = WORLD_CountryCreate(world, entry);
		}
		
		else if (line[0] == '\t' && country != WORLD_NONE) {
			unknown += scenario_claim(world, map, country, line);
		}
		
		line = strtok(nullptr, "\r\n");
	}
	
	return unknown;
}

static uint32_t scenario_claim(WORLD* const world, const MAP* const map, const uint32_t country, const char* const list)
{
	unsigned red = 0, green = 0, blue = 0;
	uint32_t unknown = 0;
	int length = 0, at = 0;
	
	while (sscanf(&list[at], " %2x%2x%2x%n", &red, &green, &blue, &length) == 3) {
		const uint32_t province = MAP_ProvinceFind(map, red | green << 8 | blue << 16);
		at += length;
		
		if (province == MAP_NONE) {
			fprintf(stderr, "province %02X%02X%02X is not on the map\n", red, green, blue);
			unknown++;
		}
		
		else {
			world->provinces.array[province].owner = country;
		}
	}
	
	return unknown;
}

static void scenario_write_countries(const SCENARIO* const scenario, scenario_text* const text)
{
	const WORLD* const world = scenario->world;
	uint32_t* const colors = (uint32_t*)scenario_allocated(malloc(((size_t)world->provinces.count + 1u) * sizeof(*colors)));
	uint32_t country = 0, province = 0, i = 0;
	scenario_append(text, "%s", scenario->notes);
	
	for (country = 0; country < world->countries.count; country++) {
		const WORLD_Country* const entry = &world->countries.array[country];
		const uint32_t red = (uint32_t)SDL_lroundf(entry->color.r * 255.0f);
		const uint32_t green = (uint32_t)SDL_lroundf(entry->color.g * 255.0f);
		const uint32_t blue = (uint32_t)SDL_lroundf(entry->color.b * 255.0f);
		uint32_t count = 0;
		
		if (!WORLD_CountryExists(world, country)) {
			continue;
		}
		
		for (province = 0; province < world->provinces.count; province++) {
			const MAP_Province* const place = MAP_ProvinceGet(scenario->map, province);
			const uint32_t color = place->system_color;
			
			if (world->provinces.array[province].owner == country && place->area > 0) {
				colors[count] = (color & 0xFFu) << 16 | (color & 0xFF00u) | (color >> 16 & 0xFFu);
				count++;
			}
		}
		
		qsort(colors, count, sizeof(*colors), scenario_compare_colors);
		scenario_append(text, "\ncountry %02X%02X%02X %s\n", red, green, blue, entry->name);
		
		for (i = 0; i < count; i++) {
			const bool is_first = i % SCENARIO_PROVINCES_PER_LINE == 0;
			const bool is_last = i + 1u == count || (i + 1u) % SCENARIO_PROVINCES_PER_LINE == 0;
			scenario_append(text, "%s%06X%s", is_first ? "\t" : " ", colors[i], is_last ? "\n" : "");
		}
	}
	
	free(colors);
}

static int scenario_compare_colors(const void* const a, const void* const b)
{
	const uint32_t x = *(const uint32_t*)a, y = *(const uint32_t*)b;
	return (x > y) - (x < y);
}

static void scenario_append(scenario_text* const text, const char* const format, ...)
{
	va_list arguments = { 0 };
	int length = 0;
	va_start(arguments, format);
	length = vsnprintf(nullptr, 0, format, arguments);
	va_end(arguments);
	
	if (length <= 0) {
		return;
	}
	
	if (text->count + (size_t)length + 1u > text->capacity) {
		text->capacity = (text->count + (size_t)length + 1u) * 2u;
		text->array = (char*)scenario_allocated(realloc(text->array, text->capacity));
	}
	
	va_start(arguments, format);
	vsnprintf(&text->array[text->count], (size_t)length + 1u, format, arguments);
	va_end(arguments);
	text->count += (size_t)length;
}

static int scenario_save_thread(void* const data)
{
	SCENARIO_Save* const save = (SCENARIO_Save*)data;
	save->succeeded = scenario_save_files(save);
	SDL_SetAtomicInt(&save->done, 1);
	return 0;
}

static bool scenario_save_files(SCENARIO_Save* const save)
{
	char image[SCENARIO_TARGET_MAXIMUM][SCENARIO_PATH_SIZE] = { 0 };
	char list[SCENARIO_TARGET_MAXIMUM][SCENARIO_PATH_SIZE] = { 0 };
	uint32_t i = 0;
	
	for (i = 0; i < save->target_count; i++) {
		const scenario_target* const target = &save->targets[i];
		bool copied = false;
		scenario_full_path(image[i], SCENARIO_PATH_SIZE, target->provinces, ".new");
		scenario_full_path(list[i], SCENARIO_PATH_SIZE, target->countries, ".new");
		
		if (!scenario_create_folder(image[i]) || !scenario_create_folder(list[i])) {
			snprintf(save->message, sizeof(save->message), "Couldn't create a folder for %s: %s", target->provinces, SDL_GetError());
			return false;
		}
		
		copied = (i == 0) ? scenario_save_image(save, image[0]) : SDL_CopyFile(image[0], image[i]);
		
		if (!copied || !SDL_SaveFile(list[i], save->countries.array, save->countries.count)) {
			if (save->message[0] == '\0') {
				snprintf(save->message, sizeof(save->message), "Couldn't write %s: %s", target->provinces, SDL_GetError());
			}
			
			return false;
		}
	}
	
	for (i = 0; i < save->target_count; i++) {
		if (!SDL_RenamePath(image[i], save->targets[i].provinces) || !SDL_RenamePath(list[i], save->targets[i].countries)) {
			snprintf(save->message, sizeof(save->message), "Couldn't replace %s: %s", save->targets[i].provinces, SDL_GetError());
			return false;
		}
	}
	
	return true;
}

static bool scenario_save_image(SCENARIO_Save* const save, const char* const path)
{
	const size_t size = (size_t)save->width * (size_t)save->height * sizeof(uint32_t);
	uint32_t width = 0, height = 0;
	uint32_t* written = nullptr;
	int status = png_encode(path, save->width, save->height, save->pixels);
	bool same = false;
	
	if (status == PNG_SUCCESS) {
		status = png_decode(path, &width, &height, &written);
	}
	
	if (status != PNG_SUCCESS) {
		snprintf(save->message, sizeof(save->message), "Couldn't write %s: %s", path, png_error(status));
		return false;
	}
	
	same = width == save->width && height == save->height && memcmp(written, save->pixels, size) == 0;
	png_free(written);
	
	if (!same) {
		snprintf(save->message, sizeof(save->message), "%s doesn't read back the way it was written", path);
	}
	
	return same;
}

static bool scenario_create_folder(const char* const file_path)
{
	char folder[SCENARIO_PATH_SIZE] = { 0 };
	size_t end = 0, i = 0;
	
	for (i = 0; file_path[i] != '\0' && i + 1u < sizeof(folder); i++) {
		folder[i] = file_path[i];
		
		if (file_path[i] == '/' || file_path[i] == '\\') {
			end = i;
		}
	}
	
	folder[end] = '\0';
	return SDL_CreateDirectory(folder);
}

