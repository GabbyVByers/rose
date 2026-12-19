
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
		.texture    = ROSE__TextureCreate(image->pixels, image->width, image->height),
		.tex_width  = image->width,
		.tex_height = image->height,
		.tex_u      = 0u,
		.tex_v      = 0u,
		.tex_du     = image->width,
		.tex_dv     = image->height,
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
	
	ROSE_ASSERT(width != 0 && width <= sprite->tex_width);
	ROSE_ASSERT(height != 0 && height <= sprite->tex_height);
	ROSE_ASSERT(xpos <= sprite->tex_width - width);
	ROSE_ASSERT(ypos <= sprite->tex_height - height);
	
	sprite->tex_u = xpos;
	sprite->tex_v = ypos;
	sprite->tex_du = width;
	sprite->tex_dv = height;
}

void ROSE_SpriteDraw(const ROSE_Sprite* sprite, const ROSE_Draw2D draw)
{
	ROSE_CHECK_ALIVE(true);
	ROSE_CHECK_FRAME(true);
	
	ROSE_ASSERT(sprite != nullptr);
	
	const float texture_width = (float)sprite->tex_width;
	const float texture_height = (float)sprite->tex_height;
	
	const ROSE_Color color = draw.color;
	const ROSE_Vec2 position = draw.position;
	const float scale = draw.scale;
	const float rotation = draw.rotation;
	const float width = (float)sprite->tex_du * scale;
	const float height = (float)sprite->tex_dv * scale;
	
	const ROSE_Vec2 pivot = {
		.x = draw.centered ? position.x + (width * 0.5f) : position.x,
		.y = draw.centered ? position.y + (height * 0.5f) : position.y,
	};
	
	const ROSE_DrawUniforms uniforms = {
		.tint = { color.r, color.g, color.b, color.a },
		.uv_rect = {
			(float)sprite->tex_u   / texture_width,
			(float)sprite->tex_v   / texture_height,
			(float)sprite->tex_du  / texture_width,
			(float)sprite->tex_dv / texture_height,
		},
		.offset = { position.x, position.y },
		.scale = { width, height },
		.pivot = { pivot.x, pivot.y },
		.rotation = rotation,
	};
	
	ROSE__Draw(rose__quad_buffer, ROSE_VERTICES_PER_QUAD, ROSE_TRIANGLES, sprite->texture, rose__nearest_sampler, uniforms);
}

