
/*
 *   Header [gui.h]
 */

#ifndef GUI_HEADER_GUARD
#define GUI_HEADER_GUARD

#include "gpu.h"
#include <stddef.h>
#include <stdint.h>

typedef struct GUI GUI;

typedef struct {
	uint32_t first;
	uint32_t last;
} GUI_Rows;

[[nodiscard]] GUI*     GUI_Create(GPU* gpu, SDL_Window* window, const char* font);
              void     GUI_Destroy(GUI* gui);
              void     GUI_Begin(GUI* gui);
              void     GUI_Draw(GUI* gui);
[[nodiscard]] bool     GUI_HasMouse(const GUI* gui);
[[nodiscard]] bool     GUI_HasKeyboard(const GUI* gui);

              void     GUI_WindowBegin(GUI* gui, const char* title, bool* is_open, float across);
              void     GUI_WindowEnd(GUI* gui);
              void     GUI_ScreenBegin(GUI* gui, const char* title);
[[nodiscard]] uint32_t GUI_Menu(GUI* gui, const char* const* labels, uint32_t count);
              void     GUI_Columns(GUI* gui, uint32_t count);
              void     GUI_Title(GUI* gui, const char* title);
[[nodiscard]] bool     GUI_Fold(GUI* gui, const char* title, bool* is_open);
              void     GUI_Text(GUI* gui, const char* format, ...) __attribute__((format(gnu_printf, 2, 3)));
              void     GUI_Paragraph(GUI* gui, uint32_t rows, const char* text);
[[nodiscard]] bool     GUI_Button(GUI* gui, const char* label);
              void     GUI_Checkbox(GUI* gui, const char* label, bool* value);
              void     GUI_Choice(GUI* gui, const char* label, uint32_t* value, uint32_t choice);
              void     GUI_Slider(GUI* gui, const char* label, float* value, float minimum, float maximum, float step);
              void     GUI_Input(GUI* gui, const char* label, char* text, size_t size);
              void     GUI_Focus(GUI* gui, const char* text);
              void     GUI_Color(GUI* gui, const char* label, MATHS_Color* color);
              void     GUI_Swatch(GUI* gui, MATHS_Color color);
              void     GUI_List(GUI* gui, GUI_Rows* rows, uint32_t count, uint32_t height);
[[nodiscard]] bool     GUI_IsHovered(const GUI* gui);

#endif /* GUI_HEADER_GUARD */

