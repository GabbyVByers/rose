
/*
 *   Header [ui.h]
 */

#ifndef UI_HEADER_GUARD
#define UI_HEADER_GUARD

#include "rose.h"
#include <stddef.h>
#include <stdint.h>

typedef struct UI UI;

typedef enum {
	UI_UNCHANGED,
	UI_CHANGING,
	UI_CHANGED,
} UI_Edit;

typedef struct {
	ROSE_Vec2 position;
	float width;
	float height;
	bool is_right;
	bool is_bar;
} UI_WindowOptions;

typedef struct {
	const ROSE_Color* swatch;
	const char* text;
	const char* detail;
	bool is_chosen;
	bool is_faint;
} UI_RowOptions;

typedef struct {
	bool is_clicked;
	bool is_double_clicked;
	bool is_hovered;
} UI_RowState;

[[nodiscard]] UI*         UI_Create(const char* font);
              void        UI_Destroy(UI* ui);
              void        UI_Begin(UI* ui);
              void        UI_End(UI* ui);
              void        UI_Draw(UI* ui);
[[nodiscard]] bool        UI_HasMouse(const UI* ui);
[[nodiscard]] bool        UI_HasKeyboard(const UI* ui);
[[nodiscard]] float       UI_LineHeight(const UI* ui);

[[nodiscard]] bool        UI_WindowBegin(UI* ui, const char* title, UI_WindowOptions options);
              void        UI_WindowEnd(UI* ui);
[[nodiscard]] bool        UI_Section(UI* ui, const char* title, bool starts_open);
              void        UI_Columns(UI* ui, uint32_t count);
              void        UI_Gap(UI* ui);
              void        UI_Blank(UI* ui);
              void        UI_Text(UI* ui, const char* format, ...) ROSE__PRINTF(2, 3);
              void        UI_TextFaint(UI* ui, const char* format, ...) ROSE__PRINTF(2, 3);
              void        UI_TextColored(UI* ui, ROSE_Color color, const char* format, ...) ROSE__PRINTF(3, 4);
              void        UI_TextRight(UI* ui, const char* format, ...) ROSE__PRINTF(2, 3);
              void        UI_Swatch(UI* ui, ROSE_Color color, const char* format, ...) ROSE__PRINTF(3, 4);
[[nodiscard]] bool        UI_Button(UI* ui, const char* label, bool is_enabled);
[[nodiscard]] bool        UI_Choice(UI* ui, const char* label, const char* shortcut, bool is_chosen);
[[nodiscard]] bool        UI_Checkbox(UI* ui, const char* label, bool* value);
[[nodiscard]] bool        UI_Slider(UI* ui, const char* label, int* value, int minimum, int maximum);
              void        UI_InputFocus(UI* ui, const char* id);
[[nodiscard]] UI_Edit     UI_Input(UI* ui, const char* id, const char* hint, char* buffer, size_t size);
[[nodiscard]] UI_Edit     UI_ColorPicker(UI* ui, const char* id, ROSE_Color* color);
              void        UI_ListReveal(UI* ui, const char* id, uint32_t index);
              void        UI_ListBegin(UI* ui, const char* id, uint32_t count, uint32_t* out_first, uint32_t* out_last);
[[nodiscard]] UI_RowState UI_ListRow(UI* ui, uint32_t index, UI_RowOptions options);
              void        UI_ListEnd(UI* ui);
              void        UI_Tooltip(UI* ui, const char* format, ...) ROSE__PRINTF(2, 3);

              void        UI_BackgroundLine(UI* ui, ROSE_Vec2 from, ROSE_Vec2 to, float thickness, ROSE_Color color);
              void        UI_BackgroundCircle(UI* ui, ROSE_Vec2 center, float radius, float thickness, ROSE_Color color);

#endif /* UI_HEADER_GUARD */

