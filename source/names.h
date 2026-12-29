
/*
 *   Header [names.h]
 */

#ifndef NAMES_HEADER_GUARD
#define NAMES_HEADER_GUARD

#include "scenario.h"
#include "settings.h"

typedef struct NAMES NAMES;

[[nodiscard]] NAMES* NAMES_Create(GPU* gpu, const char* font);
              void   NAMES_Destroy(NAMES* names);
              void   NAMES_Draw(NAMES* names, const SCENARIO* scenario);

#endif /* NAMES_HEADER_GUARD */

