
/*
 *   Source [rose_sprite.c]
 */

#include "rose_internal.h"

ROSE_Sprite* ROSE_SpriteCreate(ROSE_Texture* texture)
{
	ROSE_CHECK_ALIVE(true);
	
	ROSE_ASSERT(texture != nullptr);
	
	ROSE_Sprite* sprite = malloc(sizeof(ROSE_Sprite));
	ROSE_ASSERT(sprite != nullptr);
	
	*sprite = (ROSE_Sprite) {
		.texture = texture,
		.tex_u   = 0u,
		.tex_v   = 0u,
		.tex_du  = texture->width,
		.tex_dv  = texture->height,
	};
	
	texture->sprites++;
	
	ROSE__DebugTrackAdd(&sprite->track, "sprite");
	
	return sprite;
}

void ROSE_SpriteDestroy(ROSE_Sprite* sprite)
{
	ROSE_CHECK_ALIVE(true);
	
	if (sprite == nullptr) {
		return;
	}
	
	sprite->texture->sprites--;
	
	ROSE__DebugTrackRemove(&sprite->track);
	free(sprite);
}

void ROSE_SpriteRegion(ROSE_Sprite* sprite, const unsigned xpos, const unsigned ypos, const unsigned width, const unsigned height)
{
	ROSE_CHECK_ALIVE(true);
	
	ROSE_ASSERT(sprite != nullptr);
	
	const ROSE_Texture* texture = sprite->texture;
	
	ROSE_ASSERT(width != 0 && width <= texture->width);
	ROSE_ASSERT(height != 0 && height <= texture->height);
	ROSE_ASSERT(xpos <= texture->width - width);
	ROSE_ASSERT(ypos <= texture->height - height);
	
	sprite->tex_u = xpos;
	sprite->tex_v = ypos;
	sprite->tex_du = width;
	sprite->tex_dv = height;
}

void ROSE_SpriteSize(const ROSE_Sprite* sprite, unsigned* out_width, unsigned* out_height)
{
	ROSE_CHECK_ALIVE(true);
	
	ROSE_ASSERT(sprite != nullptr);
	
	if (out_width != nullptr) {
		*out_width = sprite->tex_du;
	}
	
	if (out_height != nullptr) {
		*out_height = sprite->tex_dv;
	}
}

void ROSE_SpriteDraw(const ROSE_Sprite* sprite, const ROSE_Draw2D draw)
{
	ROSE_CHECK_ALIVE(true);
	ROSE_CHECK_FRAME(true);
	
	ROSE_ASSERT(sprite != nullptr);
	
	const ROSE_Texture* texture = sprite->texture;
	const float texture_width = (float)texture->width;
	const float texture_height = (float)texture->height;
	
	const ROSE_Filter filter = texture->options.filter;
	const bool whole = (sprite->tex_du == texture->width) && (sprite->tex_dv == texture->height);
	
	const float inset =
		(filter == ROSE_FILTER_NEAREST) ? 0.01f :
		(whole) ? 0.0f :
		0.5f;
	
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
		.tint     = { color.r, color.g, color.b, color.a },
		.uv_rect  = {
			((float)sprite->tex_u + inset) / texture_width,
			((float)sprite->tex_v + inset) / texture_height,
			((float)sprite->tex_du - inset * 2.0f) / texture_width,
			((float)sprite->tex_dv - inset * 2.0f) / texture_height,
		},
		.offset   = { position.x, position.y },
		.scale    = { width, height },
		.pivot    = { pivot.x, pivot.y },
		.rotation = rotation,
	};
	
	SDL_GPUSampler* sampler = rose__samplers[filter][ROSE_WRAP_CLAMP];
	
	ROSE__Draw(rose__quad_buffer, ROSE_VERTICES_PER_QUAD, ROSE_TRIANGLES, texture->handle, sampler, uniforms);
}

