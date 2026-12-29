
/*
 *   Header [json.h]
 */

#ifndef JSON_HEADER_GUARD
#define JSON_HEADER_GUARD

#include "maths.h"
#include <stddef.h>
#include <stdint.h>

#define JSON_FIELD(type_name, member) { .name = #member, .offset = offsetof(type_name, member), .type = _Generic(((type_name*)nullptr)->member, \
	float: JSON_FIELD_FLOAT, \
	bool: JSON_FIELD_BOOL, \
	MATHS_Color: JSON_FIELD_COLOR) }

typedef enum {
	JSON_NULL,
	JSON_BOOLEAN,
	JSON_NUMBER,
	JSON_STRING,
	JSON_ARRAY,
	JSON_OBJECT,
} JSON_Type;

typedef enum {
	JSON_FIELD_FLOAT,
	JSON_FIELD_BOOL,
	JSON_FIELD_COLOR,
} JSON_FieldType;

typedef struct JSON JSON;

struct JSON {
	JSON_Type type;
	const char* name;
	const char* text;
	double number;
	JSON* first;
	JSON* next;
};

typedef struct {
	char name[32];
	size_t offset;
	JSON_FieldType type;
} JSON_Field;

typedef struct {
	char* array;
	uint32_t count;
	uint32_t capacity;
	uint32_t depth;
} JSON_Writer;

[[nodiscard]] JSON*       JSON_Load(const char* path, char* out_message, size_t message_size);
[[nodiscard]] const JSON* JSON_Find(const JSON* object, const char* name);
[[nodiscard]] uint32_t    JSON_Pixel(const JSON* value);
              void        JSON_ReadFields(const JSON* object, const JSON_Field* fields, size_t count, void* out_struct);

              void        JSON_Begin(JSON_Writer* writer, const char* name, char bracket);
              void        JSON_End(JSON_Writer* writer, char bracket);
              void        JSON_WriteString(JSON_Writer* writer, const char* name, const char* text);
              void        JSON_WriteNumber(JSON_Writer* writer, const char* name, float number);
              void        JSON_WriteBoolean(JSON_Writer* writer, const char* name, bool is_true);
              void        JSON_WritePixel(JSON_Writer* writer, const char* name, uint32_t pixel);
              void        JSON_WriteFields(JSON_Writer* writer, const JSON_Field* fields, size_t count, const void* from_struct);

#endif /* JSON_HEADER_GUARD */

