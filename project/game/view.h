
/*
 *   Header [view.h]
 */

#ifndef VIEW_HEADER_GUARD
#define VIEW_HEADER_GUARD

#include "names.h"
#include "scenario.h"

typedef enum {
	VIEW_PROVINCES,
	VIEW_COUNTRIES,
	VIEW_POPULATION,
	VIEW_MODE_COUNT,
} VIEW_Mode;

typedef struct {
	VIEW_Mode mode;
	bool has_names;
	NAMES* names;
} VIEW;

[[nodiscard]] VIEW* VIEW_Create(ENGINE* engine, const char* font);
              void  VIEW_Destroy(VIEW* view);
              void  VIEW_Update(VIEW* view, SCENARIO* scenario);
              void  VIEW_HighlightHovered(const VIEW* view, MAP* map);
              void  VIEW_Draw(VIEW* view, SCENARIO* scenario);

#endif /* VIEW_HEADER_GUARD */

