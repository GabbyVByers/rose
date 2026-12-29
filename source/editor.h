
/*
 *   Header [editor.h]
 */

#ifndef EDITOR_HEADER_GUARD
#define EDITOR_HEADER_GUARD

#include "gui.h"
#include "scenario.h"
#include "settings.h"

typedef struct EDITOR EDITOR;

typedef struct {
	const char* folder;
	const char* copies;
} EDITOR_Options;

[[nodiscard]] EDITOR* EDITOR_Create(GPU* gpu, GUI* gui, SCENARIO* scenario, EDITOR_Options options);
              void    EDITOR_Destroy(EDITOR* editor);
              void    EDITOR_Update(EDITOR* editor);
              void    EDITOR_Draw(const EDITOR* editor);

#endif /* EDITOR_HEADER_GUARD */

