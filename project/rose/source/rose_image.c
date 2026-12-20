
/*
 *   Source [rose_image.c]
 */

#include "rose_internal.h"

static uint32_t   rose__cast_pixel(ROSE_Color);
static ROSE_Color rose__cast_color(uint32_t);

ROSE_Image* ROSE_ImageCreate(const unsigned width, const unsigned height)
{
	ROSE_Image* image = malloc(sizeof(ROSE_Image));
	ROSE_ASSERT(image != nullptr);
	
	uint32_t* pixels = nullptr;
	size_t count = 0;
	
	if (width != 0) {
		ROSE_ASSERT(height <= SIZE_MAX / sizeof(uint32_t) / width);
		count = (size_t)width * height;
	}
	
	if (count != 0) {
		pixels = malloc(count * sizeof(uint32_t));
		ROSE_ASSERT(pixels != nullptr);
		memset(pixels, 0xFF, count * sizeof(uint32_t));
	}
	
	*image = (ROSE_Image) {
		.width  = width,
		.height = height,
		.pixels = pixels,
	};
	
	ROSE__DebugTrackAdd(&image->track, "image");
	
	return image;
}

void ROSE_ImageDestroy(ROSE_Image* image)
{
	if (image == nullptr) {
		return;
	}
	
	ROSE__DebugTrackRemove(&image->track);
	free(image->pixels);
	free(image);
}

ROSE_Image* ROSE_ImageLoadPNG(const char* path)
{
	ROSE_ASSERT(path != nullptr);
	
	uint32_t width = 0;
	uint32_t height = 0;
	uint32_t* pixels = nullptr;
	
	char* true_path = ROSE__PathResolve(path);
	PNG_CHECK(png_decode(true_path, &width, &height, &pixels), true_path);
	ROSE__PathFree(true_path);
	
	ROSE_Image* image = malloc(sizeof(ROSE_Image));
	ROSE_ASSERT(image != nullptr);
	
	*image = (ROSE_Image) {
		.width  = (unsigned)width,
		.height = (unsigned)height,
		.pixels = pixels,
	};
	
	ROSE__DebugTrackAdd(&image->track, "image");
	
	return image;
}

void ROSE_ImageSavePNG(const ROSE_Image* image, const char* path)
{
	ROSE_ASSERT(image != nullptr);
	ROSE_ASSERT(path != nullptr);
	
	const uint32_t width = (uint32_t)image->width;
	const uint32_t height = (uint32_t)image->height;
	
	char* true_path = ROSE__PathResolve(path);
	PNG_CHECK(png_encode(true_path, width, height, image->pixels), true_path);
	ROSE__PathFree(true_path);
}

ROSE_Color ROSE_ImageGetPixel(const ROSE_Image* image, const unsigned xpos, const unsigned ypos)
{
	ROSE_ASSERT(image != nullptr);
	
	ROSE_ASSERT(xpos < image->width);
	ROSE_ASSERT(ypos < image->height);
	
	const size_t index = (size_t)ypos * image->width + xpos;
	return rose__cast_color(image->pixels[index]);
}

// ReSharper disable once CppParameterMayBeConstPtrOrRef
void ROSE_ImageSetPixel(ROSE_Image* image, const unsigned xpos, const unsigned ypos, const ROSE_Color color)
{
	ROSE_ASSERT(image != nullptr);
	
	ROSE_ASSERT(xpos < image->width);
	ROSE_ASSERT(ypos < image->height);
	
	const size_t index = (size_t)ypos * image->width + xpos;
	image->pixels[index] = rose__cast_pixel(color);
}

// ReSharper disable once CppParameterMayBeConstPtrOrRef
void ROSE_ImageFill(ROSE_Image* image, const ROSE_Color color)
{
	ROSE_ASSERT(image != nullptr);
	
	const uint32_t pixel = rose__cast_pixel(color);
	const size_t count = (size_t)image->width * image->height;
	
	for (size_t i = 0; i < count; i++) {
		image->pixels[i] = pixel;
	}
}

void ROSE_ImageResize(ROSE_Image* image, const unsigned width, const unsigned height)
{
	ROSE_ASSERT(image != nullptr);
	
	uint32_t* pixels = nullptr;
	size_t count = 0;
	
	if (width != 0) {
		ROSE_ASSERT(height <= SIZE_MAX / sizeof(uint32_t) / width);
		count = (size_t)width * height;
	}
	
	if (count != 0) {
		pixels = malloc(count * sizeof(uint32_t));
		ROSE_ASSERT(pixels != nullptr);
		memset(pixels, 0xFF, count * sizeof(uint32_t));
	}
	
	const bool copy =
		pixels != nullptr &&
		image->pixels != nullptr;
	
	if (copy) {
		const unsigned copy_width = (width < image->width) ? width : image->width;
		const unsigned copy_height = (height < image->height) ? height : image->height;
		
		for (unsigned y = 0; y < copy_height; y++) {
			const size_t src_index = (size_t)y * image->width;
			const size_t dst_index = (size_t)y * width;
			const size_t copy_size = copy_width * sizeof(uint32_t);
			memcpy(pixels + dst_index, image->pixels + src_index, copy_size);
		}
	}
	
	free(image->pixels);
	
	image->width = width;
	image->height = height;
	image->pixels = pixels;
}

void ROSE_ImageSize(const ROSE_Image* image, unsigned* out_width, unsigned* out_height)
{
	ROSE_ASSERT(image != nullptr);
	
	if (out_width != nullptr) {
		*out_width = image->width;
	}
	
	if (out_height != nullptr) {
		*out_height = image->height;
	}
}

uint32_t* ROSE_ImageCopyPixels(const ROSE_Image* image)
{
	ROSE_ASSERT(image != nullptr);
	
	const size_t count = (size_t)image->width * image->height;
	
	if (count == 0) {
		return nullptr;
	}
	
	uint32_t* pixels = malloc(count * sizeof(uint32_t));
	ROSE_ASSERT(pixels != nullptr);
	memcpy(pixels, image->pixels, count * sizeof(uint32_t));
	
	return pixels;
}

void ROSE_ImageFreePixels(void* pixels)
{
	free(pixels);
}

static uint32_t rose__cast_pixel(const ROSE_Color color)
{
	return
		((uint32_t)(ROSE_Clamp(color.r, 0.0f, 1.0f) * 255.0f + 0.5f))       |
		((uint32_t)(ROSE_Clamp(color.g, 0.0f, 1.0f) * 255.0f + 0.5f) << 8)  |
		((uint32_t)(ROSE_Clamp(color.b, 0.0f, 1.0f) * 255.0f + 0.5f) << 16) |
		((uint32_t)(ROSE_Clamp(color.a, 0.0f, 1.0f) * 255.0f + 0.5f) << 24);
}

static ROSE_Color rose__cast_color(const uint32_t pixel)
{
	return (ROSE_Color) {
		.r = (float)(uint8_t)(pixel)       / 255.0f,
		.g = (float)(uint8_t)(pixel >> 8)  / 255.0f,
		.b = (float)(uint8_t)(pixel >> 16) / 255.0f,
		.a = (float)(uint8_t)(pixel >> 24) / 255.0f,
	};
}

