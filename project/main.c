
/*
 *   Source [main.c]
 */

#include "rose.h"

int main(void)
{
	ROSE_Init("Chess Engine", 500, 500);
	
	while (ROSE_WindowIsOpen()) {
		ROSE_FrameClear(ROSE_COLOR_BLUE);
		ROSE_FrameRender();
	}
	
	ROSE_Quit();
}

