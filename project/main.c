
/*
 *   Source [main.c]
 */

#include "rose.h"
#include "game/map.h"

typedef int8_t  Int8;
typedef int16_t Int16;
typedef int32_t Int32;
typedef int64_t Int64;

typedef uint8_t  uInt8;
typedef uint16_t uInt16;
typedef uint32_t uInt32;
typedef uint64_t uInt64;

typedef struct Province {
	ROSE_Color system_color;
	struct { ROSE_Sprite* sprite; ROSE_Draw2D draw; } border;
	struct { ROSE_Sprite* sprite; ROSE_Draw2D draw; } province;
	struct { uInt32* array; uInt32 count; } neighbours;
} Province;

typedef struct WorldMap {
	
	struct { Province* array; uInt32 count; } provinces;
} WorldMap;

int main(void)
{
	ROSE_Init("My Window", 1920, 1080);
	
	ROSE_Image* province_image = ROSE_ImageLoadPNG("textures/world.png");
	
	uint32_t width, height;
	ROSE_ImageSize(province_image, &width, &height);
	uint32_t* pixels = ROSE_ImageCopyPixels(province_image);
	
	MAP map = MAP_Create(pixels, width, height);
	ROSE_ImageFreePixels(pixels);
	
	while (ROSE_WindowIsOpen()) {
		ROSE_WindowClearFrame(ROSE_COLOR_RED);
		ROSE_WindowRenderFrame();
	}
	
	ROSE_ImageDestroy(province_image);
	MAP_Destroy(&map);
	
	ROSE_Quit();
}

