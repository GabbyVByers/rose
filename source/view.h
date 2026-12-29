
/*
 *   Header [view.h]
 */

#ifndef VIEW_HEADER_GUARD
#define VIEW_HEADER_GUARD

#include "capitals.h"
#include "names.h"
#include "scenario.h"
#include "settings.h"

typedef struct {
	NAMES* names;
	CAPITALS* capitals;
	bool is_open;
} VIEW;

[[nodiscard]] VIEW* VIEW_Create(GPU* gpu, const char* font);
              void  VIEW_Destroy(VIEW* view);
              void  VIEW_ShowWindow(VIEW* view, GUI* gui, const MAP* map);
              void  VIEW_Update(SCENARIO* scenario);
              void  VIEW_Draw(VIEW* view, SCENARIO* scenario);

#endif /* VIEW_HEADER_GUARD */

