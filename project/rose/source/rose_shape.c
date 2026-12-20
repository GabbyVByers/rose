
/*
 *   Source [rose_shape.c]
 */

#include "rose_internal.h"

ROSE_Shape* ROSE_ShapeCreate(const ROSE_Vertex2D* vertices, const unsigned count)
{
	ROSE_CHECK_ALIVE(true);
	
	ROSE_ASSERT(vertices != nullptr);
	ROSE_ASSERT(count != 0);
	ROSE_ASSERT(count <= UINT32_MAX / sizeof(ROSE_Vertex2D));
	
	const uint32_t size = (uint32_t)(count * sizeof(ROSE_Vertex2D));
	
	ROSE_Shape* shape = malloc(sizeof(ROSE_Shape));
	ROSE_ASSERT(shape != nullptr);
	
	*shape = (ROSE_Shape) {
		.buffer   = ROSE__VertexBufferCreate(size),
		.capacity = count,
		.count    = count,
	};
	
	ROSE__VertexBufferUpload(shape->buffer, vertices, size);
	
	ROSE__DebugTrackAdd(&shape->track, "shape");
	
	return shape;
}

void ROSE_ShapeDestroy(ROSE_Shape* shape)
{
	ROSE_CHECK_ALIVE(true);
	
	if (shape == nullptr) {
		return;
	}
	
	SDL_ReleaseGPUBuffer(rose__device, shape->buffer);
	ROSE__DebugTrackRemove(&shape->track);
	free(shape);
}

void ROSE_ShapeUpdate(ROSE_Shape* shape, const ROSE_Vertex2D* vertices, const unsigned count)
{
	ROSE_CHECK_ALIVE(true);
	
	ROSE_ASSERT(shape != nullptr);
	ROSE_ASSERT(vertices != nullptr);
	ROSE_ASSERT(count != 0);
	ROSE_ASSERT(count <= UINT32_MAX / sizeof(ROSE_Vertex2D));
	
	ROSE__VertexBufferGrow(&shape->buffer, &shape->capacity, count, sizeof(ROSE_Vertex2D));
	ROSE__VertexBufferUpload(shape->buffer, vertices, (uint32_t)(count * sizeof(ROSE_Vertex2D)));
	shape->count = count;
}

void ROSE_ShapeDraw(const ROSE_Shape* shape, const ROSE_Draw2D draw)
{
	ROSE_CHECK_ALIVE(true);
	ROSE_CHECK_FRAME(true);
	
	ROSE_ASSERT(shape != nullptr);
	
	const ROSE_Color color = draw.color;
	const ROSE_Vec2 position = draw.position;
	const float scale = draw.scale;
	const ROSE_Texture* texture = draw.texture;
	const ROSE_Primitive primitive = draw.primitive;
	const float rotation = draw.rotation;
	
	const ROSE_DrawUniforms uniforms = {
		.tint     = { color.r, color.g, color.b, color.a },
		.uv_rect  = { 0.0f, 0.0f, 1.0f, 1.0f },
		.offset   = { position.x, position.y },
		.scale    = { scale, scale },
		.pivot    = { position.x, position.y },
		.rotation = rotation,
	};
	
	SDL_GPUTexture* handle =
		(texture != nullptr) ?
		texture->handle :
		rose__white_texture;
	
	const ROSE_TextureOptions options =
		(texture != nullptr) ?
		texture->options :
		ROSE_TEXTURE_DEFAULT;
	
	SDL_GPUSampler* sampler = rose__samplers[options.filter][options.wrap];
	
	ROSE__Draw(shape->buffer, shape->count, primitive, handle, sampler, uniforms);
}

