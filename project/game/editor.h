
/*
 *   Header [editor.h]
 */

#ifndef EDITOR_HEADER_GUARD
#define EDITOR_HEADER_GUARD

#include "scenario.h"
#include "view.h"
#include <stdint.h>

typedef struct EDITOR EDITOR;

typedef struct {
	const char* font;
	const char* copies;
	const SCENARIO_Paths* targets;
	uint32_t target_count;
} EDITOR_Options;

[[nodiscard]] EDITOR* EDITOR_Create(ENGINE* engine, SCENARIO* scenario, VIEW* view, EDITOR_Options options);
              void    EDITOR_Destroy(EDITOR* editor);
              void    EDITOR_Update(EDITOR* editor);
              void    EDITOR_Draw(EDITOR* editor);

#endif /* EDITOR_HEADER_GUARD */

