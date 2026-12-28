
/*
 *   Source [main.c]
 */

#include "rose.h"

int main(void)
{
	ROSE_Init("My Window", 1920, 1080);
	
	while (ROSE_WindowIsOpen()) {
		ROSE_WindowClearFrame(ROSE_COLOR_RED);
		ROSE_WindowRenderFrame();
	}
	
	ROSE_Quit();
}

