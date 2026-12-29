
/*
 *   Source [scenario.c]
 */

#include "scenario.h"
#include "json.h"
#include "memory.h"
#include "png.h"
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

constexpr static uint32_t SCENARIO_POPULATION = 1'196'838'401u;
constexpr static size_t SCENARIO_FOLDER_SIZE = 960u;
constexpr static size_t SCENARIO_PATH_SIZE = 1024u;
constexpr static size_t SCENARIO_MESSAGE_SIZE = 4096u;

constexpr static uint32_t scenario_biome_pixels[WORLD_BIOME_COUNT] = {
	[WORLD_BIOME_PLAINS] = 0xFF64C8B4u,
	[WORLD_BIOME_FOREST] = 0xFF37783Cu,
	[WORLD_BIOME_JUNGLE] = 0xFF235A0Fu,
	[WORLD_BIOME_DESERT] = 0xFF82C8E6u,
	[WORLD_BIOME_MARSH] = 0xFFA08C46u,
	[WORLD_BIOME_TUNDRA] = 0xFFE6DCD2u,
	[WORLD_BIOME_HILLS] = 0xFF4682AAu,
	[WORLD_BIOME_MOUNTAINS] = 0xFF5F646Eu,
};

struct SCENARIO_Save {
	SDL_Thread* thread;
	SDL_AtomicInt done;
	char folder[SCENARIO_FOLDER_SIZE];
	uint32_t width;
	uint32_t height;
	uint32_t* pixels;
	JSON_Writer countries;
	bool succeeded;
	char message[SCENARIO_MESSAGE_SIZE];
};

static uint32_t* scenario_load_image(SCENARIO*, const char*, const char*, char*, size_t);
static bool scenario_load_ground(SCENARIO*, const char*, char*, size_t);
static uint32_t scenario_density(uint32_t);
static uint32_t scenario_biome(uint32_t);
static uint64_t scenario_weight(SCENARIO_Ground);
static void scenario_tally_provinces(SCENARIO*);
static void scenario_apply_tallies(const SCENARIO*);
static bool scenario_country_holds(const SCENARIO*, uint32_t, uint32_t);
static uint32_t scenario_read_countries(WORLD*, const MAP*, const JSON*);
static uint32_t scenario_claim(WORLD*, const MAP*, uint32_t, const JSON*);
static void scenario_write_countries(const SCENARIO*, JSON_Writer*);
static void scenario_write_provinces(const SCENARIO*, uint32_t, JSON_Writer*);
static int scenario_compare_pixels(const void*, const void*);
static int scenario_save_thread(void*);
static bool scenario_save_files(SCENARIO_Save*);
static bool scenario_save_image(SCENARIO_Save*, const char*);

/*
 *   API
 */

SCENARIO* SCENARIO_Create(GPU* const gpu, const char* const folder)
{
	SCENARIO* const scenario = MEMORY_CREATE(SCENARIO, 1);
	char message[SCENARIO_MESSAGE_SIZE] = { 0 };
	bool is_loaded = false;
	scenario->gpu = gpu;
	is_loaded = scenario_load_ground(scenario, folder, message, sizeof(message));
	is_loaded = is_loaded && SCENARIO_Load(scenario, folder, message, sizeof(message));
	
	if (message[0] != '\0') {
		fprintf(stderr, "%s\n", message);
	}
	
	if (!is_loaded) {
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
	free(scenario->ground_at);
	free(scenario->tallies.array);
	free(scenario);
}

bool SCENARIO_Load(SCENARIO* const scenario, const char* const folder, char* const out_message, const size_t message_size)
{
	char path[SCENARIO_PATH_SIZE] = { 0 };
	uint32_t* pixels = nullptr;
	JSON* countries = nullptr;
	MAP* map = nullptr;
	uint32_t unknown = 0, i = 0;
	snprintf(path, sizeof(path), "%s/%s", folder, SCENARIO_FILES[SCENARIO_FILE_COUNTRIES]);
	countries = JSON_Load(path, out_message, message_size);
	
	if (countries == nullptr) {
		return false;
	}
	
	if (countries->type != JSON_ARRAY) {
		snprintf(out_message, message_size, "%s should be a list of countries", path);
		free(countries);
		return false;
	}
	
	pixels = scenario_load_image(scenario, folder, SCENARIO_FILES[SCENARIO_FILE_PROVINCES], out_message, message_size);
	
	if (pixels == nullptr) {
		free(countries);
		return false;
	}
	
	map = MAP_Create(scenario->gpu, pixels, scenario->width, scenario->height);
	png_free(pixels);
	
	if (scenario->map != nullptr) {
		const MATHS_Vec2 middle = MAP_FromScreen(scenario->map, MATHS_Vec2Scale(GPU_FrameSize(scenario->gpu), 0.5f));
		MAP_Focus(map, middle, MAP_Zoom(scenario->map));
	}
	
	WORLD_Destroy(scenario->world);
	MAP_Destroy(scenario->map);
	scenario->map = map;
	scenario->selected = MAP_NONE;
	scenario->world = WORLD_Create(MAP_ProvinceCount(map));
	unknown = scenario_read_countries(scenario->world, map, countries);
	free(countries);
	
	if (unknown > 0) {
		snprintf(out_message, message_size, "%u provinces in %s are not on the map", unknown, path);
	}
	
	scenario_tally_provinces(scenario);
	SCENARIO_Refresh(scenario);
	
	for (i = 0; i < scenario->world->countries.count; i++) {
		scenario->world->countries.array[i].capital = SCENARIO_CountryCapital(scenario, i);
	}
	
	return true;
}

void SCENARIO_Refresh(SCENARIO* const scenario)
{
	MAP_Refresh(scenario->map);
	
	if (scenario->tallies_changed) {
		scenario_apply_tallies(scenario);
		scenario->tallies_changed = false;
		scenario->version++;
	}
}

void SCENARIO_Paint(SCENARIO* const scenario, const uint32_t x, const uint32_t y, const uint32_t province)
{
	const uint32_t before = MAP_ProvinceAtPixel(scenario->map, x, y);
	const SCENARIO_Ground ground = scenario->ground_at[(size_t)y * (size_t)scenario->width + (size_t)x];
	
	if (before == province) {
		return;
	}
	
	if (before != MAP_NONE) {
		scenario->tallies.array[before].people -= scenario_weight(ground);
		scenario->tallies.array[before].biomes[ground.biome]--;
	}
	
	if (province != MAP_NONE) {
		scenario->tallies.array[province].people += scenario_weight(ground);
		scenario->tallies.array[province].biomes[ground.biome]++;
	}
	
	scenario->tallies_changed = true;
	MAP_Paint(scenario->map, x, y, province);
}

uint32_t SCENARIO_ProvinceCreate(SCENARIO* const scenario)
{
	(void)WORLD_ProvinceCreate(scenario->world, (WORLD_Province) { .owner = WORLD_NONE });
	MEMORY_PUSH(&scenario->tallies, (SCENARIO_Tally) { .people = 0 });
	return MAP_ProvinceCreate(scenario->map);
}

void SCENARIO_ProvinceSetOwner(SCENARIO* const scenario, const uint32_t province, const uint32_t owner)
{
	WORLD_Province* const changed = &scenario->world->provinces.array[province];
	
	if (changed->owner != owner) {
		changed->owner = owner;
		scenario->version++;
	}
}

void SCENARIO_CountrySet(SCENARIO* const scenario, const uint32_t country, const WORLD_Country value)
{
	WORLD_Country* const changed = &scenario->world->countries.array[country];
	
	if (memcmp(changed, &value, sizeof(value)) != 0) {
		*changed = value;
		scenario->version++;
	}
}

uint32_t SCENARIO_CountryCapital(const SCENARIO* const scenario, const uint32_t country)
{
	const WORLD* const world = scenario->world;
	uint32_t capital = world->countries.array[country].capital, i = 0;
	
	if (scenario_country_holds(scenario, country, capital)) {
		return capital;
	}
	
	capital = WORLD_NONE;
	
	for (i = 0; i < world->provinces.count; i++) {
		const bool is_larger = capital == WORLD_NONE || world->provinces.array[i].population > world->provinces.array[capital].population;
		capital = (is_larger && scenario_country_holds(scenario, country, i)) ? i : capital;
	}
	
	return capital;
}

SCENARIO_Save* SCENARIO_SaveStart(const SCENARIO* const scenario, const char* const folder)
{
	SCENARIO_Save* const save = MEMORY_CREATE(SCENARIO_Save, 1);
	snprintf(save->folder, sizeof(save->folder), "%s", folder);
	save->width = scenario->width;
	save->height = scenario->height;
	save->pixels = MEMORY_CREATE(uint32_t, (size_t)save->width * (size_t)save->height);
	MAP_ReadPixels(scenario->map, save->pixels);
	scenario_write_countries(scenario, &save->countries);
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

static uint32_t* scenario_load_image(SCENARIO* const scenario, const char* const folder, const char* const file,
	char* const out_message, const size_t message_size)
{
	char path[SCENARIO_PATH_SIZE] = { 0 };
	uint32_t width = 0, height = 0;
	uint32_t* pixels = nullptr;
	int status = PNG_SUCCESS;
	snprintf(path, sizeof(path), "%s/%s", folder, file);
	status = png_decode(path, &width, &height, &pixels);
	
	if (status != PNG_SUCCESS) {
		snprintf(out_message, message_size, "%s: %s", path, png_error(status));
		return nullptr;
	}
	
	if (scenario->width == 0) {
		scenario->width = width;
		scenario->height = height;
	}
	
	if (width != scenario->width || height != scenario->height) {
		snprintf(out_message, message_size, "%s is %ux%u, but this map is %ux%u", path, width, height, scenario->width, scenario->height);
		png_free(pixels);
		return nullptr;
	}
	
	return pixels;
}

static bool scenario_load_ground(SCENARIO* const scenario, const char* const folder, char* const out_message, const size_t message_size)
{
	uint32_t* const people = scenario_load_image(scenario, folder, "population.png", out_message, message_size);
	uint32_t* const biomes = (people != nullptr) ? scenario_load_image(scenario, folder, "biomes.png", out_message, message_size) : nullptr;
	const size_t pixel_count = (size_t)scenario->width * (size_t)scenario->height;
	size_t i = 0;
	
	if (biomes != nullptr) {
		scenario->ground_at = MEMORY_CREATE(SCENARIO_Ground, pixel_count);
		
		for (i = 0; i < pixel_count; i++) {
			scenario->ground_at[i] = (SCENARIO_Ground) {
				.density = scenario_density(people[i]) & 0xFFFu,
				.biome = scenario_biome(biomes[i]) & 0xFu,
			};
		}
	}
	
	png_free(people);
	png_free(biomes);
	return scenario->ground_at != nullptr;
}

static uint32_t scenario_density(const uint32_t pixel)
{
	return (pixel == MAP_PIXEL_OCEAN) ? 0u : ((255u - (pixel & 0xFFu)) + (255u - (pixel >> 8 & 0xFFu)));
}

static uint32_t scenario_biome(const uint32_t pixel)
{
	uint32_t biome = 0;
	
	while (biome < WORLD_BIOME_COUNT && scenario_biome_pixels[biome] != pixel) {
		biome++;
	}
	
	return biome;
}

static uint64_t scenario_weight(const SCENARIO_Ground ground)
{
	return (uint64_t)ground.density * (uint64_t)ground.density * (uint64_t)ground.density;
}

static void scenario_tally_provinces(SCENARIO* const scenario)
{
	const uint32_t count = MAP_ProvinceCount(scenario->map);
	uint32_t i = 0, x = 0, y = 0;
	scenario->tallies.count = 0;
	scenario->tallies_changed = true;
	
	for (i = 0; i < count; i++) {
		MEMORY_PUSH(&scenario->tallies, (SCENARIO_Tally) { .people = 0 });
	}
	
	for (y = 0; y < scenario->height; y++) {
		for (x = 0; x < scenario->width; x++) {
			const uint32_t province = MAP_ProvinceAtPixel(scenario->map, x, y);
			const SCENARIO_Ground ground = scenario->ground_at[(size_t)y * (size_t)scenario->width + (size_t)x];
			
			if (province != MAP_NONE) {
				scenario->tallies.array[province].people += scenario_weight(ground);
				scenario->tallies.array[province].biomes[ground.biome]++;
			}
		}
	}
}

static void scenario_apply_tallies(const SCENARIO* const scenario)
{
	const uint32_t count = scenario->tallies.count;
	uint64_t total = 0, reached = 0;
	uint32_t given = 0, i = 0, biome = 0;
	
	for (i = 0; i < count; i++) {
		total += scenario->tallies.array[i].people;
	}
	
	for (i = 0; i < count; i++) {
		const SCENARIO_Tally* const tally = &scenario->tallies.array[i];
		WORLD_Province* const province = &scenario->world->provinces.array[i];
		uint32_t goal = 0;
		reached += tally->people;
		goal = (total > 0) ? (uint32_t)((double)reached / (double)total * (double)SCENARIO_POPULATION) : 0u;
		province->population = goal - given;
		province->biome = WORLD_BIOME_PLAINS;
		given = goal;
		
		for (biome = 0; biome < WORLD_BIOME_COUNT; biome++) {
			province->biome = (tally->biomes[biome] > tally->biomes[province->biome]) ? (WORLD_Biome)biome : province->biome;
		}
	}
}

static bool scenario_country_holds(const SCENARIO* const scenario, const uint32_t country, const uint32_t province)
{
	return province != WORLD_NONE && scenario->world->provinces.array[province].owner == country && MAP_ProvinceGet(scenario->map, province)->area > 0;
}

static uint32_t scenario_read_countries(WORLD* const world, const MAP* const map, const JSON* const countries)
{
	const JSON* item = nullptr;
	uint32_t unknown = 0;
	
	for (item = countries->first; item != nullptr; item = item->next) {
		const char* const name = JSON_Find(item, "name")->text;
		WORLD_Country country = {
			.color = MATHS_PixelColor(0xFF000000u | JSON_Pixel(JSON_Find(item, "color"))),
			.capital = MAP_ProvinceFind(map, JSON_Pixel(JSON_Find(item, "capital"))),
		};
		SDL_utf8strlcpy(country.name, (name[0] == '\0') ? "Unnamed" : name, sizeof(country.name));
		unknown += scenario_claim(world, map, WORLD_CountryCreate(world, country), JSON_Find(item, "provinces"));
	}
	
	return unknown;
}

static uint32_t scenario_claim(WORLD* const world, const MAP* const map, const uint32_t country, const JSON* const provinces)
{
	const JSON* item = nullptr;
	uint32_t unknown = 0;
	
	for (item = provinces->first; item != nullptr; item = item->next) {
		const uint32_t province = MAP_ProvinceFind(map, JSON_Pixel(item));
		
		if (province == MAP_NONE) {
			fprintf(stderr, "province %s is not on the map\n", item->text);
			unknown++;
		}
		
		else {
			world->provinces.array[province].owner = country;
		}
	}
	
	return unknown;
}

static void scenario_write_countries(const SCENARIO* const scenario, JSON_Writer* const writer)
{
	const WORLD* const world = scenario->world;
	uint32_t i = 0;
	JSON_Begin(writer, nullptr, '[');
	
	for (i = 0; i < world->countries.count; i++) {
		const WORLD_Country* const country = &world->countries.array[i];
		
		if (WORLD_CountryExists(world, i)) {
			const uint32_t capital = SCENARIO_CountryCapital(scenario, i);
			JSON_Begin(writer, nullptr, '{');
			JSON_WriteString(writer, "name", country->name);
			JSON_WritePixel(writer, "color", MATHS_ColorPixel(country->color));
			
			if (capital != WORLD_NONE) {
				JSON_WritePixel(writer, "capital", MAP_ProvinceGet(scenario->map, capital)->system_color);
			}
			
			scenario_write_provinces(scenario, i, writer);
			JSON_End(writer, '}');
		}
	}
	
	JSON_End(writer, ']');
}

static void scenario_write_provinces(const SCENARIO* const scenario, const uint32_t country, JSON_Writer* const writer)
{
	const uint32_t province_count = scenario->world->provinces.count;
	uint32_t* const pixels = MEMORY_CREATE(uint32_t, province_count);
	uint32_t count = 0, i = 0;
	
	for (i = 0; i < province_count; i++) {
		if (scenario_country_holds(scenario, country, i)) {
			pixels[count] = MAP_ProvinceGet(scenario->map, i)->system_color;
			count++;
		}
	}
	
	qsort(pixels, count, sizeof(*pixels), scenario_compare_pixels);
	JSON_Begin(writer, "provinces", '[');
	
	for (i = 0; i < count; i++) {
		JSON_WritePixel(writer, nullptr, pixels[i]);
	}
	
	JSON_End(writer, ']');
	free(pixels);
}

static int scenario_compare_pixels(const void* const a, const void* const b)
{
	const uint32_t x = SDL_Swap32(*(const uint32_t*)a), y = SDL_Swap32(*(const uint32_t*)b);
	return (x > y) - (x < y);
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
	char paths[SCENARIO_FILE_COUNT][SCENARIO_PATH_SIZE] = { 0 };
	char new_paths[SCENARIO_FILE_COUNT][SCENARIO_PATH_SIZE] = { 0 };
	bool is_written = SDL_CreateDirectory(save->folder);
	uint32_t i = 0;
	
	for (i = 0; i < SCENARIO_FILE_COUNT; i++) {
		snprintf(paths[i], SCENARIO_PATH_SIZE, "%s/%s", save->folder, SCENARIO_FILES[i]);
		snprintf(new_paths[i], SCENARIO_PATH_SIZE, "%s/%s.new", save->folder, SCENARIO_FILES[i]);
	}
	
	is_written = is_written && scenario_save_image(save, new_paths[SCENARIO_FILE_PROVINCES]);
	is_written = is_written && SDL_SaveFile(new_paths[SCENARIO_FILE_COUNTRIES], save->countries.array, save->countries.count);
	
	for (i = 0; i < SCENARIO_FILE_COUNT; i++) {
		is_written = is_written && SDL_RenamePath(new_paths[i], paths[i]);
	}
	
	if (!is_written && save->message[0] == '\0') {
		snprintf(save->message, sizeof(save->message), "Couldn't write to %s: %s", save->folder, SDL_GetError());
	}
	
	return is_written;
}

static bool scenario_save_image(SCENARIO_Save* const save, const char* const path)
{
	const size_t size = (size_t)save->width * (size_t)save->height * sizeof(uint32_t);
	uint32_t width = 0, height = 0;
	uint32_t* written = nullptr;
	int status = png_encode(path, save->width, save->height, save->pixels);
	bool is_same = false;
	
	if (status == PNG_SUCCESS) {
		status = png_decode(path, &width, &height, &written);
	}
	
	if (status != PNG_SUCCESS) {
		snprintf(save->message, sizeof(save->message), "Couldn't write %s: %s", path, png_error(status));
		return false;
	}
	
	is_same = width == save->width && height == save->height && memcmp(written, save->pixels, size) == 0;
	png_free(written);
	
	if (!is_same) {
		snprintf(save->message, sizeof(save->message), "%s doesn't read back the way it was written", path);
	}
	
	return is_same;
}

