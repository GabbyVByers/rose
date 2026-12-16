
/*
 *   Source [rose_mesh.c]
 */

#include "rose_internal.h"

ROSE_Mesh* ROSE_MeshCreate(const ROSE_Vertex3D* vertices, const unsigned count)
{
	ROSE_CHECK_ALIVE(true);
	ROSE_CHECK_FRAME(false);
	
	ROSE_ASSERT(vertices != nullptr);
	ROSE_ASSERT(count != 0);
	ROSE_ASSERT(count <= UINT32_MAX / sizeof(ROSE_Vertex3D));
	
	const uint32_t size = (uint32_t)(count * sizeof(ROSE_Vertex3D));
	
	ROSE_Mesh* mesh = malloc(sizeof(ROSE_Mesh));
	ROSE_ASSERT(mesh != nullptr);
	
	*mesh = (ROSE_Mesh) {
		.buffer   = ROSE__VertexBufferCreate(size),
		.capacity = count,
		.count    = count,
	};
	
	ROSE__VertexBufferUpload(mesh->buffer, vertices, size);
	
	rose__mesh_count++;
	
	return mesh;
}

void ROSE_MeshDestroy(ROSE_Mesh* mesh)
{
	ROSE_CHECK_ALIVE(true);
	
	if (mesh == nullptr) {
		return;
	}
	
	SDL_ReleaseGPUBuffer(rose__device, mesh->buffer);
	free(mesh);
	
	rose__mesh_count--;
}

void ROSE_MeshUpdate(ROSE_Mesh* mesh, const ROSE_Vertex3D* vertices, const unsigned count)
{
	ROSE_CHECK_ALIVE(true);
	
	ROSE_ASSERT(mesh != nullptr);
	ROSE_ASSERT(vertices != nullptr);
	ROSE_ASSERT(count != 0);
	ROSE_ASSERT(count <= UINT32_MAX / sizeof(ROSE_Vertex3D));
	
	if (count > mesh->capacity) {
		const unsigned capacity = (count > mesh->capacity * 2) ? count : mesh->capacity * 2;
		ROSE_ASSERT(capacity <= UINT32_MAX / sizeof(ROSE_Vertex3D));
		
		SDL_ReleaseGPUBuffer(rose__device, mesh->buffer);
		mesh->buffer = ROSE__VertexBufferCreate((uint32_t)(capacity * sizeof(ROSE_Vertex3D)));
		mesh->capacity = capacity;
	}
	
	ROSE__VertexBufferUpload(mesh->buffer, vertices, (uint32_t)(count * sizeof(ROSE_Vertex3D)));
	mesh->count = count;
}

void ROSE_MeshDraw(const ROSE_Mesh* mesh, const ROSE_Draw3D draw, const ROSE_Camera camera)
{
	ROSE_CHECK_ALIVE(true);
	ROSE_CHECK_FRAME(true);
	
	ROSE_ASSERT(mesh != nullptr);
	ROSE_ASSERT((unsigned)draw.primitive < ROSE_PRIMITIVE_COUNT);
	ROSE_ASSERT(camera.fov_degrees > 0.0f && camera.fov_degrees < 180.0f);
	ROSE_ASSERT(camera.near_plane > 0.0f && camera.near_plane < camera.far_plane);
	
	if (rose__render_pass == nullptr) {
		return;
	}
	
	const ROSE_Color color = draw.color;
	const ROSE_Texture* texture = draw.texture;
	const ROSE_Primitive primitive = draw.primitive;
	const float aspect = (float)rose__swapchain_width / (float)rose__swapchain_height;
	
	const ROSE_Matrix model = ROSE_MatrixModel(draw.position, draw.orientation, draw.scale);
	const ROSE_Matrix view = ROSE_MatrixView(camera.position, camera.orientation);
	const ROSE_Matrix project = ROSE_MatrixProject(camera.fov_degrees, aspect, camera.near_plane, camera.far_plane);
	
	const ROSE_MeshUniforms uniforms = {
		.mvp  = ROSE_MatrixMVP(model, view, project),
		.tint = { color.r, color.g, color.b, color.a },
	};
	
	SDL_GPUTexture* handle =
		(texture != nullptr) ?
		texture->handle :
		rose__white_texture;
	
	const SDL_GPUBufferBinding buffer_binding = {
		.buffer = mesh->buffer,
	};
	
	const SDL_GPUTextureSamplerBinding sampler_binding = {
		.texture = handle,
		.sampler = rose__nearest_sampler,
	};
	
	ROSE__PipelineBind(rose__pipelines_3d[primitive]);
	SDL_BindGPUVertexBuffers(rose__render_pass, 0, &buffer_binding, 1);
	SDL_BindGPUFragmentSamplers(rose__render_pass, 0, &sampler_binding, 1);
	SDL_PushGPUVertexUniformData(rose__command_buffer, 0, &uniforms, sizeof(uniforms));
	SDL_DrawGPUPrimitives(rose__render_pass, mesh->count, 1, 0, 0);
}

