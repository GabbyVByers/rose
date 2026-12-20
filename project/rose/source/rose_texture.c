
/*
 *   Source [rose_texture.c]
 */

#include "rose_internal.h"

ROSE_Texture* ROSE_TextureCreate(const ROSE_Image* image, const ROSE_TextureOptions options)
{
	ROSE_CHECK_ALIVE(true);
	
	ROSE_ASSERT(image != nullptr);
	ROSE_ASSERT(image->pixels != nullptr);
	ROSE_ASSERT((unsigned)options.filter < ROSE_FILTER_COUNT);
	ROSE_ASSERT((unsigned)options.wrap < ROSE_WRAP_COUNT);
	
	ROSE_Texture* texture = malloc(sizeof(ROSE_Texture));
	ROSE_ASSERT(texture != nullptr);
	
	*texture = (ROSE_Texture) {
		.handle  = ROSE__TextureCreate(image->pixels, image->width, image->height, options.mipmaps),
		.width   = image->width,
		.height  = image->height,
		.sprites = 0u,
		.options = options,
	};
	
	rose__texture_count++;
	
	return texture;
}

void ROSE_TextureDestroy(ROSE_Texture* texture)
{
	ROSE_CHECK_ALIVE(true);
	
	if (texture == nullptr) {
		return;
	}
	
	ROSE_ASSERT(texture->sprites == 0);
	
	SDL_ReleaseGPUTexture(rose__device, texture->handle);
	free(texture);
	
	rose__texture_count--;
}

// ReSharper disable once CppParameterMayBeConstPtrOrRef
void ROSE_TextureUpdate(ROSE_Texture* texture, const ROSE_Image* image)
{
	ROSE_CHECK_ALIVE(true);
	
	ROSE_ASSERT(texture != nullptr);
	ROSE_ASSERT(image != nullptr);
	ROSE_ASSERT(image->width == texture->width);
	ROSE_ASSERT(image->height == texture->height);
	
	ROSE__TextureUpload(texture->handle, image->pixels, image->width, image->height, texture->options.mipmaps);
}

