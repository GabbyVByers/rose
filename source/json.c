
/*
 *   Source [json.c]
 */

#include "json.h"
#include "memory.h"
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

constexpr static size_t JSON_NUMBER_SIZE = 32u;
constexpr static char JSON_SPACES[] = " \t\r\n";

static const JSON json_nothing = { .type = JSON_NULL, .text = "" };

typedef struct {
	char* at;
	char* end;
	JSON* values;
	uint32_t count;
	const char* problem;
	const char* problem_at;
} json_reader;

static JSON* json_read_value(json_reader*, const char*);
static void json_read_items(json_reader*, JSON*);
static const char* json_read_string(json_reader*);
static char* json_read_escape(json_reader*, char*);
static void json_read_number(json_reader*, JSON*);
static void json_read_word(json_reader*, JSON*, const char*, JSON_Type, double);
static bool json_accept(json_reader*, char);
static void json_fail(json_reader*, const char*);
static void json_start_item(JSON_Writer*, const char*);
static void json_start_line(JSON_Writer*);
static void json_put(JSON_Writer*, const char*);
static void json_put_string(JSON_Writer*, const char*);

/*
 *   API
 */

JSON* JSON_Load(const char* const path, char* const out_message, const size_t message_size)
{
	size_t size = 0, count = 1, line = 1, i = 0;
	char* const text = (char*)SDL_LoadFile(path, &size);
	JSON* json = nullptr;
	char* copy = nullptr;
	json_reader reader = { .count = 0 };
	
	if (text == nullptr) {
		snprintf(out_message, message_size, "%s", SDL_GetError());
		return nullptr;
	}
	
	for (i = 0; i < size; i++) {
		count += (text[i] == ',' || text[i] == '[' || text[i] == '{') ? 1u : 0u;
	}
	
	json = (JSON*)MEMORY_Cleared(1, count * sizeof(JSON) + size + 1u);
	copy = (char*)&json[count];
	memcpy(copy, text, size);
	reader = (json_reader) { .at = copy, .end = &copy[size], .values = json };
	(void)json_read_value(&reader, nullptr);
	reader.at += strspn(reader.at, JSON_SPACES);
	
	if (reader.at != reader.end) {
		json_fail(&reader, "there is more text after the end");
	}
	
	if (reader.problem != nullptr) {
		for (i = 0; i < (size_t)(reader.problem_at - copy); i++) {
			line += (text[i] == '\n') ? 1u : 0u;
		}
		
		snprintf(out_message, message_size, "%s, line %zu: %s", path, line, reader.problem);
		free(json);
		json = nullptr;
	}
	
	SDL_free(text);
	return json;
}

const JSON* JSON_Find(const JSON* const object, const char* const name)
{
	const JSON* value = object->first;
	
	while (value != nullptr && (value->name == nullptr || strcmp(value->name, name) != 0)) {
		value = value->next;
	}
	
	return (value == nullptr) ? &json_nothing : value;
}

uint32_t JSON_Pixel(const JSON* const value)
{
	unsigned red = 0, green = 0, blue = 0;
	const bool is_color = strlen(value->text) == 6u && sscanf(value->text, "%2x%2x%2x", &red, &green, &blue) == 3;
	return is_color ? (0xFF000000u | blue << 16 | green << 8 | red) : 0u;
}

void JSON_ReadFields(const JSON* const object, const JSON_Field* const fields, const size_t count, void* const out_struct)
{
	size_t i = 0;
	
	for (i = 0; i < count; i++) {
		const JSON* const value = JSON_Find(object, fields[i].name);
		void* const member = (char*)out_struct + fields[i].offset;
		
		if (fields[i].type == JSON_FIELD_FLOAT && value->type == JSON_NUMBER) {
			*(float*)member = (float)value->number;
		}
		
		else if (fields[i].type == JSON_FIELD_BOOL && value->type == JSON_BOOLEAN) {
			*(bool*)member = value->number != 0.0;
		}
		
		else if (fields[i].type == JSON_FIELD_COLOR && JSON_Pixel(value) != 0) {
			*(MATHS_Color*)member = MATHS_PixelColor(JSON_Pixel(value));
		}
	}
}

void JSON_Begin(JSON_Writer* const writer, const char* const name, const char bracket)
{
	json_start_item(writer, name);
	MEMORY_PUSH(writer, bracket);
	writer->depth++;
}

void JSON_End(JSON_Writer* const writer, const char bracket)
{
	const char last = writer->array[writer->count - 1u];
	writer->depth--;
	
	if (last != '{' && last != '[') {
		json_start_line(writer);
	}
	
	MEMORY_PUSH(writer, bracket);
	
	if (writer->depth == 0) {
		MEMORY_PUSH(writer, '\n');
	}
}

void JSON_WriteString(JSON_Writer* const writer, const char* const name, const char* const text)
{
	json_start_item(writer, name);
	json_put_string(writer, text);
}

void JSON_WriteNumber(JSON_Writer* const writer, const char* const name, const float number)
{
	char text[JSON_NUMBER_SIZE] = { 0 };
	snprintf(text, sizeof(text), "%.7g", (double)number);
	json_start_item(writer, name);
	json_put(writer, text);
}

void JSON_WriteBoolean(JSON_Writer* const writer, const char* const name, const bool is_true)
{
	json_start_item(writer, name);
	json_put(writer, is_true ? "true" : "false");
}

void JSON_WritePixel(JSON_Writer* const writer, const char* const name, const uint32_t pixel)
{
	char text[JSON_NUMBER_SIZE] = { 0 };
	snprintf(text, sizeof(text), "%02X%02X%02X", pixel & 0xFFu, pixel >> 8 & 0xFFu, pixel >> 16 & 0xFFu);
	JSON_WriteString(writer, name, text);
}

void JSON_WriteFields(JSON_Writer* const writer, const JSON_Field* const fields, const size_t count, const void* const from_struct)
{
	size_t i = 0;
	
	for (i = 0; i < count; i++) {
		const void* const member = (const char*)from_struct + fields[i].offset;
		
		switch (fields[i].type) {
			case (JSON_FIELD_FLOAT): { JSON_WriteNumber(writer, fields[i].name, *(const float*)member); } break;
			case (JSON_FIELD_BOOL): { JSON_WriteBoolean(writer, fields[i].name, *(const bool*)member); } break;
			case (JSON_FIELD_COLOR): { JSON_WritePixel(writer, fields[i].name, MATHS_ColorPixel(*(const MATHS_Color*)member)); } break;
		}
	}
}

/*
 *   Internal
 */

static JSON* json_read_value(json_reader* const reader, const char* const name)
{
	JSON* const value = &reader->values[reader->count];
	reader->count++;
	value->name = name;
	value->text = "";
	
	if (json_accept(reader, '{')) {
		value->type = JSON_OBJECT;
		json_read_items(reader, value);
	}
	
	else if (json_accept(reader, '[')) {
		value->type = JSON_ARRAY;
		json_read_items(reader, value);
	}
	
	else {
		switch (*reader->at) {
			case ('"'): { value->type = JSON_STRING; value->text = json_read_string(reader); } break;
			case ('t'): { json_read_word(reader, value, "true", JSON_BOOLEAN, 1.0); } break;
			case ('f'): { json_read_word(reader, value, "false", JSON_BOOLEAN, 0.0); } break;
			case ('n'): { json_read_word(reader, value, "null", JSON_NULL, 0.0); } break;
			default: { json_read_number(reader, value); } break;
		}
	}
	
	return value;
}

static void json_read_items(json_reader* const reader, JSON* const parent)
{
	const bool is_object = parent->type == JSON_OBJECT;
	const char end = is_object ? '}' : ']';
	JSON** link = &parent->first;
	
	if (json_accept(reader, end)) {
		return;
	}
	
	do {
		const char* const name = is_object ? json_read_string(reader) : nullptr;
		
		if (is_object && !json_accept(reader, ':')) {
			json_fail(reader, "expected a \":\" after the name");
		}
		
		*link = json_read_value(reader, name);
		link = &(*link)->next;
	} while (json_accept(reader, ','));
	
	if (!json_accept(reader, end)) {
		json_fail(reader, is_object ? "expected a \",\" or \"}\"" : "expected a \",\" or \"]\"");
	}
}

static const char* json_read_string(json_reader* const reader)
{
	const bool is_string = json_accept(reader, '"');
	char* const text = reader->at;
	char* out = text;
	
	if (!is_string) {
		json_fail(reader, "expected a name in quotes");
		return "";
	}
	
	while (*reader->at != '"') {
		if ((unsigned char)*reader->at < ' ') {
			json_fail(reader, "a text has no closing quote");
			return "";
		}
		
		if (*reader->at == '\\') {
			out = json_read_escape(reader, out);
		}
		
		else {
			*out = *reader->at;
			out++;
			reader->at++;
		}
	}
	
	reader->at++;
	*out = '\0';
	return text;
}

static char* json_read_escape(json_reader* const reader, char* const out)
{
	constexpr static char letters[] = "\"\\/bfnrt";
	constexpr static char meanings[] = "\"\\/\b\f\n\r\t";
	const char letter = reader->at[1];
	const char* const found = (letter != '\0') ? strchr(letters, letter) : nullptr;
	char digits[5] = { 0 };
	
	if (found != nullptr) {
		*out = meanings[found - letters];
		reader->at += 2;
		return &out[1];
	}
	
	if (letter == 'u' && strspn(&reader->at[2], "0123456789ABCDEFabcdef") >= 4u) {
		memcpy(digits, &reader->at[2], 4u);
		reader->at += 6;
		return SDL_UCS4ToUTF8((Uint32)strtoul(digits, nullptr, 16), out);
	}
	
	json_fail(reader, "unknown character after a \"\\\"");
	return out;
}

static void json_read_number(json_reader* const reader, JSON* const value)
{
	const size_t length = strspn(reader->at, "+-.0123456789Ee");
	char* end = nullptr;
	value->type = JSON_NUMBER;
	value->number = strtod(reader->at, &end);
	
	if (length == 0 || end != &reader->at[length]) {
		json_fail(reader, "expected a value");
	}
	
	else {
		reader->at = end;
	}
}

static void json_read_word(json_reader* const reader, JSON* const value, const char* const word, const JSON_Type type, const double number)
{
	const size_t length = strlen(word);
	value->type = type;
	value->number = number;
	
	if (strncmp(reader->at, word, length) != 0) {
		json_fail(reader, "expected a value");
	}
	
	else {
		reader->at += length;
	}
}

static bool json_accept(json_reader* const reader, const char character)
{
	reader->at += strspn(reader->at, JSON_SPACES);
	
	if (*reader->at != character) {
		return false;
	}
	
	reader->at++;
	return true;
}

static void json_fail(json_reader* const reader, const char* const problem)
{
	if (reader->problem == nullptr) {
		reader->problem = problem;
		reader->problem_at = reader->at;
	}
	
	reader->at = reader->end;
}

static void json_start_item(JSON_Writer* const writer, const char* const name)
{
	const char last = (writer->count > 0) ? writer->array[writer->count - 1u] : '[';
	
	if (last != '{' && last != '[') {
		MEMORY_PUSH(writer, ',');
	}
	
	if (writer->count > 0) {
		json_start_line(writer);
	}
	
	if (name != nullptr) {
		json_put_string(writer, name);
		json_put(writer, ": ");
	}
}

static void json_start_line(JSON_Writer* const writer)
{
	uint32_t i = 0;
	MEMORY_PUSH(writer, '\n');
	
	for (i = 0; i < writer->depth; i++) {
		MEMORY_PUSH(writer, '\t');
	}
}

static void json_put(JSON_Writer* const writer, const char* const text)
{
	const char* at = text;
	
	while (*at != '\0') {
		MEMORY_PUSH(writer, *at);
		at++;
	}
}

static void json_put_string(JSON_Writer* const writer, const char* const text)
{
	const char* at = text;
	MEMORY_PUSH(writer, '"');
	
	while (*at != '\0') {
		if ((unsigned char)*at < ' ') {
			char escape[8] = { 0 };
			snprintf(escape, sizeof(escape), "\\u%04X", (unsigned)*at);
			json_put(writer, escape);
		}
		
		else {
			if (*at == '"' || *at == '\\') {
				MEMORY_PUSH(writer, '\\');
			}
			
			MEMORY_PUSH(writer, *at);
		}
		
		at++;
	}
	
	MEMORY_PUSH(writer, '"');
}

