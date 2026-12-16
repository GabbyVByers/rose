
/*
 *   Source [rose_sprite.c]
 */

#include "rose_internal.h"

ROSE_Sprite* ROSE_SpriteCreate(const ROSE_Image* image)
{
	ROSE_CHECK_ALIVE(true);
	ROSE_CHECK_FRAME(false);
	
	ROSE_ASSERT(image != nullptr);
	ROSE_ASSERT(image->pixels != nullptr);
	
	ROSE_Sprite* sprite = malloc(sizeof(ROSE_Sprite));
	ROSE_ASSERT(sprite != nullptr);
	
	*sprite = (ROSE_Sprite) {
		.texture        = ROSE__TextureCreate(image->pixels, image->width, image->height),
		.texture_width  = image->width,
		.texture_height = image->height,
		.xpos           = 0,
		.ypos           = 0,
		.width          = image->width,
		.height         = image->height,
	};
	
	rose__sprite_count++;
	
	return sprite;
}

void ROSE_SpriteDestroy(ROSE_Sprite* sprite)
{
	ROSE_CHECK_ALIVE(true);
	
	if (sprite == nullptr) {
		return;
	}
	
	SDL_ReleaseGPUTexture(rose__device, sprite->texture);
	free(sprite);
	
	rose__sprite_count--;
}

void ROSE_SpriteRegion(ROSE_Sprite* sprite, const unsigned xpos, const unsigned ypos, const unsigned width, const unsigned height)
{
	ROSE_CHECK_ALIVE(true);
	
	ROSE_ASSERT(sprite != nullptr);
	
	ROSE_ASSERT(width != 0 && width <= sprite->texture_width);
	ROSE_ASSERT(height != 0 && height <= sprite->texture_height);
	ROSE_ASSERT(xpos <= sprite->texture_width - width);
	ROSE_ASSERT(ypos <= sprite->texture_height - height);
	
	sprite->xpos = xpos;
	sprite->ypos = ypos;
	sprite->width = width;
	sprite->height = height;
}

void ROSE_SpriteDraw(const ROSE_Sprite* sprite, const ROSE_Draw2D draw)
{
	ROSE_CHECK_ALIVE(true);
	ROSE_CHECK_FRAME(true);
	
	ROSE_ASSERT(sprite != nullptr);
	
	const float texture_width = (float)sprite->texture_width;
	const float texture_height = (float)sprite->texture_height;
	
	const ROSE_Color color = draw.color;
	const ROSE_Vec2 position = draw.position;
	const float scale = draw.scale;
	const ROSE_Vec2 pivot = draw.pivot;
	const float rotation = draw.rotation;
	
	const ROSE_DrawUniforms uniforms = {
		.tint = { color.r, color.g, color.b, color.a },
		.uv_rect = {
			(float)sprite->xpos   / texture_width,
			(float)sprite->ypos   / texture_height,
			(float)sprite->width  / texture_width,
			(float)sprite->height / texture_height,
		},
		.offset = { position.x, position.y },
		.scale = { (float)sprite->width * scale, (float)sprite->height * scale },
		.pivot = { position.x + pivot.x, position.y + pivot.y },
		.rotation = rotation,
	};
	
	ROSE__Draw(rose__quad_buffer, ROSE_VERTICES_PER_QUAD, ROSE_TRIANGLES, sprite->texture, rose__nearest_sampler, uniforms);
}

