
/*
 *   Header [capitals.h]
 */

#ifndef CAPITALS_HEADER_GUARD
#define CAPITALS_HEADER_GUARD

#include "scenario.h"
#include "settings.h"

typedef struct CAPITALS CAPITALS;

[[nodiscard]] CAPITALS* CAPITALS_Create(GPU* gpu);
              void      CAPITALS_Destroy(CAPITALS* capitals);
              void      CAPITALS_Draw(CAPITALS* capitals, const SCENARIO* scenario);

#endif /* CAPITALS_HEADER_GUARD */

