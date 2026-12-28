
/*
 *   Header [names.h]
 */

#ifndef NAMES_HEADER_GUARD
#define NAMES_HEADER_GUARD

#include "map.h"
#include "world.h"

typedef struct NAMES NAMES;

[[nodiscard]] NAMES* NAMES_Create(ENGINE* engine, const char* font);
              void   NAMES_Destroy(NAMES* names);
              void   NAMES_Draw(NAMES* names, const MAP* map, const WORLD* world);

#endif /* NAMES_HEADER_GUARD */

