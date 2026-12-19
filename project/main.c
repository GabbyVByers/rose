
/*
 *   Source [main.c]
 */

#include "rose.h"

int main(void)
{
	ROSE_Init("My Window", 1920, 1080);
	
	while (ROSE_WindowIsOpen()) {
		ROSE_FrameClear(ROSE_COLOR_BLUE);
		ROSE_FrameRender();
	}
	
	ROSE_Quit();
}

