
/*
 *   Source [rose_internal.c]
 */

#define ROSE_DEFINE_GLOBALS
#include "rose_internal.h"

static constexpr uint32_t ROSE_UPLOAD_BUFFER_SIZE = 1024u * 1024u;

static SDL_GPUTransferBuffer* rose__transfer_create(uint32_t);
static void rose__transfer_write(SDL_GPUTransferBuffer*, const void*, uint32_t, bool);
static void rose__transfer_write_pixels(SDL_GPUTransferBuffer*, const uint32_t*, size_t);

SDL_GPUTexture* ROSE__TextureCreate(const uint32_t* pixels, const unsigned width, const unsigned height, const bool mipmaps)
{
	ROSE_ASSERT(pixels != nullptr);
	ROSE_ASSERT(width != 0 && height != 0);
	
	SDL_GPUTextureUsageFlags usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
	uint32_t levels = 1;
	
	if (mipmaps) {
		usage |= SDL_GPU_TEXTUREUSAGE_COLOR_TARGET;
		levels += (uint32_t)SDL_MostSignificantBitIndex32((width > height) ? width : height);
	}
	
	const SDL_GPUTextureCreateInfo texture_info = {
		.type = SDL_GPU_TEXTURETYPE_2D,
		.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,
		.usage = usage,
		.width = width,
		.height = height,
		.layer_count_or_depth = 1,
		.num_levels = levels,
	};
	
	SDL_GPUTexture* texture;
	SDL_CHECK(texture = SDL_CreateGPUTexture(rose__device, &texture_info));
	
	ROSE__TextureUpload(texture, pixels, width, height, mipmaps);
	
	return texture;
}

void ROSE__TextureUpload(SDL_GPUTexture* texture, const uint32_t* pixels, const unsigned width, const unsigned height, const bool mipmaps)
{
	ROSE_ASSERT(texture != nullptr);
	ROSE_ASSERT(pixels != nullptr);
	ROSE_ASSERT(width != 0 && height != 0);
	ROSE_ASSERT(height <= UINT32_MAX / sizeof(uint32_t) / width);
	
	const size_t count = (size_t)width * height;
	
	SDL_GPUTransferBuffer* transfer = rose__transfer_create((uint32_t)(count * sizeof(uint32_t)));
	rose__transfer_write_pixels(transfer, pixels, count);
	
	const SDL_GPUTextureTransferInfo source = {
		.transfer_buffer = transfer,
		.pixels_per_row = width,
		.rows_per_layer = height,
	};
	
	const SDL_GPUTextureRegion destination = {
		.texture = texture,
		.w = width,
		.h = height,
		.d = 1,
	};
	
	SDL_GPUCommandBuffer* command_buffer;
	SDL_GPUCopyPass* copy_pass;
	SDL_CHECK(command_buffer = SDL_AcquireGPUCommandBuffer(rose__device));
	SDL_CHECK(copy_pass = SDL_BeginGPUCopyPass(command_buffer));
	SDL_UploadToGPUTexture(copy_pass, &source, &destination, true);
	SDL_EndGPUCopyPass(copy_pass);
	
	if (mipmaps && (width > 1 || height > 1)) {
		SDL_GenerateMipmapsForGPUTexture(command_buffer, texture);
	}
	
	SDL_CHECK(SDL_SubmitGPUCommandBuffer(command_buffer));
	
	SDL_ReleaseGPUTransferBuffer(rose__device, transfer);
}

SDL_GPUBuffer* ROSE__VertexBufferCreate(const uint32_t size)
{
	ROSE_ASSERT(size != 0);
	
	const SDL_GPUBufferCreateInfo buffer_info = {
		.usage = SDL_GPU_BUFFERUSAGE_VERTEX,
		.size = size,
	};
	
	SDL_GPUBuffer* buffer;
	SDL_CHECK(buffer = SDL_CreateGPUBuffer(rose__device, &buffer_info));
	
	return buffer;
}

void ROSE__VertexBufferGrow(SDL_GPUBuffer** buffer, unsigned* capacity, const unsigned count, const size_t stride)
{
	ROSE_ASSERT(buffer != nullptr);
	ROSE_ASSERT(capacity != nullptr);
	ROSE_ASSERT(stride != 0);
	
	if (count <= *capacity) {
		return;
	}
	
	const unsigned grown = (count > *capacity * 2) ? count : *capacity * 2;
	ROSE_ASSERT(grown <= UINT32_MAX / stride);
	
	if (*buffer != nullptr) {
		SDL_ReleaseGPUBuffer(rose__device, *buffer);
	}
	
	*buffer = ROSE__VertexBufferCreate((uint32_t)(grown * stride));
	*capacity = grown;
}

void ROSE__VertexBufferUpload(SDL_GPUBuffer* buffer, const void* data, const uint32_t size)
{
	ROSE_ASSERT(buffer != nullptr);
	ROSE_ASSERT(data != nullptr);
	ROSE_ASSERT(size != 0);
	
	if (rose__upload_buffer == nullptr) {
		rose__upload_buffer = rose__transfer_create(ROSE_UPLOAD_BUFFER_SIZE);
	}
	
	const bool temporary = size > ROSE_UPLOAD_BUFFER_SIZE;
	SDL_GPUTransferBuffer* transfer = temporary ? rose__transfer_create(size) : rose__upload_buffer;
	rose__transfer_write(transfer, data, size, !temporary);
	
	const SDL_GPUTransferBufferLocation source = {
		.transfer_buffer = transfer,
	};
	
	const SDL_GPUBufferRegion destination = {
		.buffer = buffer,
		.size = size,
	};
	
	SDL_GPUCommandBuffer* command_buffer;
	SDL_GPUCopyPass* copy_pass;
	SDL_CHECK(command_buffer = SDL_AcquireGPUCommandBuffer(rose__device));
	SDL_CHECK(copy_pass = SDL_BeginGPUCopyPass(command_buffer));
	SDL_UploadToGPUBuffer(copy_pass, &source, &destination, true);
	SDL_EndGPUCopyPass(copy_pass);
	SDL_CHECK(SDL_SubmitGPUCommandBuffer(command_buffer));
	
	if (temporary) {
		SDL_ReleaseGPUTransferBuffer(rose__device, transfer);
	}
}

char* ROSE__PathResolve(const char* path)
{
	ROSE_ASSERT(path != nullptr);
	
	bool absolute = path[0] == '/';
	
	#ifdef _WIN32
	absolute = absolute || path[0] == '\\' || (path[0] != '\0' && path[1] == ':');
	#endif
	
	const char* base_path = "";
	
	if (!absolute) {
		SDL_CHECK(base_path = SDL_GetBasePath());
	}
	
	char* full_path;
	SDL_CHECK(SDL_asprintf(&full_path, "%s%s", base_path, path) >= 0);
	
	return full_path;
}

void ROSE__PathFree(char* path)
{
	SDL_free(path);
}

void ROSE__ShaderLoad(const char* path, uint8_t** out_code, size_t* out_size)
{
	ROSE_ASSERT(path != nullptr);
	ROSE_ASSERT(out_code != nullptr);
	ROSE_ASSERT(out_size != nullptr);
	
	char* full_path = ROSE__PathResolve(path);
	
	size_t size = 0;
	uint8_t* code;
	SDL_CHECK(code = SDL_LoadFile(full_path, &size));
	ROSE__PathFree(full_path);
	
	uint32_t magic = 0;
	ROSE_ASSERT(size >= sizeof(magic) && size % sizeof(magic) == 0);
	memcpy(&magic, code, sizeof(magic));
	ROSE_ASSERT(magic == 0x07230203u);
	
	*out_code = code;
	*out_size = size;
}

SDL_GPUShader* ROSE__ShaderCreate(const uint8_t* code, const size_t size, const SDL_GPUShaderStage stage, const uint32_t sampler_count, const uint32_t uniform_count)
{
	const SDL_GPUShaderCreateInfo info = {
		.code_size = size,
		.code = code,
		.entrypoint = "main",
		.format = SDL_GPU_SHADERFORMAT_SPIRV,
		.stage = stage,
		.num_samplers = sampler_count,
		.num_uniform_buffers = uniform_count,
	};
	
	SDL_GPUShader* shader;
	SDL_CHECK(shader = SDL_CreateGPUShader(rose__device, &info));
	
	return shader;
}

void ROSE__PipelinesCreate(void)
{
	static constexpr SDL_GPUPrimitiveType primitive_types[ROSE_PRIMITIVE_COUNT] = {
		[ROSE_TRIANGLES] = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST,
		[ROSE_LINES]     = SDL_GPU_PRIMITIVETYPE_LINELIST,
		[ROSE_POINTS]    = SDL_GPU_PRIMITIVETYPE_POINTLIST,
	};
	
	uint8_t* vertex_2d_code;
	size_t vertex_2d_size;
	ROSE__ShaderLoad("shaders/rose.vert.spv", &vertex_2d_code, &vertex_2d_size);
	SDL_GPUShader* vertex_2d_shader = ROSE__ShaderCreate(vertex_2d_code, vertex_2d_size, SDL_GPU_SHADERSTAGE_VERTEX, 0, 1);
	SDL_free(vertex_2d_code);
	
	uint8_t* vertex_3d_code;
	size_t vertex_3d_size;
	ROSE__ShaderLoad("shaders/rose3d.vert.spv", &vertex_3d_code, &vertex_3d_size);
	SDL_GPUShader* vertex_3d_shader = ROSE__ShaderCreate(vertex_3d_code, vertex_3d_size, SDL_GPU_SHADERSTAGE_VERTEX, 0, 1);
	SDL_free(vertex_3d_code);
	
	uint8_t* fragment_code;
	size_t fragment_size;
	ROSE__ShaderLoad("shaders/rose.frag.spv", &fragment_code, &fragment_size);
	SDL_GPUShader* fragment_shader = ROSE__ShaderCreate(fragment_code, fragment_size, SDL_GPU_SHADERSTAGE_FRAGMENT, 1, 0);
	SDL_free(fragment_code);
	
	const SDL_GPUVertexBufferDescription vertex_buffer_2d = {
		.slot = 0,
		.pitch = sizeof(ROSE_Vertex2D),
		.input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX,
	};
	
	const SDL_GPUVertexAttribute vertex_attributes_2d[] = {
		{ .location = 0, .buffer_slot = 0, .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, .offset = offsetof(ROSE_Vertex2D, position)  },
		{ .location = 1, .buffer_slot = 0, .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, .offset = offsetof(ROSE_Vertex2D, texcoords) },
		{ .location = 2, .buffer_slot = 0, .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, .offset = offsetof(ROSE_Vertex2D, color)     },
	};
	
	const SDL_GPUVertexBufferDescription vertex_buffer_3d = {
		.slot = 0,
		.pitch = sizeof(ROSE_Vertex3D),
		.input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX,
	};
	
	const SDL_GPUVertexAttribute vertex_attributes_3d[] = {
		{ .location = 0, .buffer_slot = 0, .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, .offset = offsetof(ROSE_Vertex3D, position)  },
		{ .location = 1, .buffer_slot = 0, .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, .offset = offsetof(ROSE_Vertex3D, texcoords) },
		{ .location = 2, .buffer_slot = 0, .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, .offset = offsetof(ROSE_Vertex3D, color)     },
	};
	
	const SDL_GPUColorTargetDescription color_target = {
		.format = SDL_GetGPUSwapchainTextureFormat(rose__device, rose__window),
		.blend_state = {
			.src_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE,
			.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA,
			.color_blend_op = SDL_GPU_BLENDOP_ADD,
			.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE,
			.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA,
			.alpha_blend_op = SDL_GPU_BLENDOP_ADD,
			.enable_blend = true,
		},
	};
	
	SDL_GPUGraphicsPipelineCreateInfo info_2d = {
		.vertex_shader = vertex_2d_shader,
		.fragment_shader = fragment_shader,
		.vertex_input_state = {
			.vertex_buffer_descriptions = &vertex_buffer_2d,
			.num_vertex_buffers = 1,
			.vertex_attributes = vertex_attributes_2d,
			.num_vertex_attributes = SDL_arraysize(vertex_attributes_2d),
		},
		.target_info = {
			.color_target_descriptions = &color_target,
			.num_color_targets = 1,
			.depth_stencil_format = rose__depth_format,
			.has_depth_stencil_target = true,
		},
	};
	
	SDL_GPUGraphicsPipelineCreateInfo info_3d = {
		.vertex_shader = vertex_3d_shader,
		.fragment_shader = fragment_shader,
		.vertex_input_state = {
			.vertex_buffer_descriptions = &vertex_buffer_3d,
			.num_vertex_buffers = 1,
			.vertex_attributes = vertex_attributes_3d,
			.num_vertex_attributes = SDL_arraysize(vertex_attributes_3d),
		},
		.rasterizer_state = {
			.enable_depth_clip = true,
		},
		.depth_stencil_state = {
			.compare_op = SDL_GPU_COMPAREOP_LESS,
			.enable_depth_test = true,
			.enable_depth_write = true,
		},
		.target_info = {
			.color_target_descriptions = &color_target,
			.num_color_targets = 1,
			.depth_stencil_format = rose__depth_format,
			.has_depth_stencil_target = true,
		},
	};
	
	for (unsigned i = 0; i < ROSE_PRIMITIVE_COUNT; i++) {
		info_2d.primitive_type = primitive_types[i];
		info_3d.primitive_type = primitive_types[i];
		SDL_CHECK(rose__pipelines_2d[i] = SDL_CreateGPUGraphicsPipeline(rose__device, &info_2d));
		SDL_CHECK(rose__pipelines_3d[i] = SDL_CreateGPUGraphicsPipeline(rose__device, &info_3d));
	}
	
	SDL_ReleaseGPUShader(rose__device, vertex_2d_shader);
	SDL_ReleaseGPUShader(rose__device, vertex_3d_shader);
	SDL_ReleaseGPUShader(rose__device, fragment_shader);
}

void ROSE__PipelineBind(SDL_GPUGraphicsPipeline* pipeline)
{
	ROSE_ASSERT(pipeline != nullptr);
	ROSE_ASSERT(rose__render_pass != nullptr);
	
	if (pipeline != rose__bound_pipeline) {
		SDL_BindGPUGraphicsPipeline(rose__render_pass, pipeline);
		rose__bound_pipeline = pipeline;
	}
}

void ROSE__Draw(SDL_GPUBuffer* buffer, const unsigned count, const ROSE_Primitive primitive, SDL_GPUTexture* texture, SDL_GPUSampler* sampler, ROSE_DrawUniforms uniforms)
{
	ROSE_ASSERT(buffer != nullptr);
	ROSE_ASSERT(texture != nullptr);
	ROSE_ASSERT(sampler != nullptr);
	ROSE_ASSERT((unsigned)primitive < ROSE_PRIMITIVE_COUNT);
	
	if (rose__render_pass == nullptr) {
		return;
	}
	
	uniforms.screen[0] = (float)rose__swapchain_width;
	uniforms.screen[1] = (float)rose__swapchain_height;
	
	const SDL_GPUBufferBinding buffer_binding = {
		.buffer = buffer,
	};
	
	const SDL_GPUTextureSamplerBinding sampler_binding = {
		.texture = texture,
		.sampler = sampler,
	};
	
	ROSE__PipelineBind(rose__pipelines_2d[primitive]);
	SDL_BindGPUVertexBuffers(rose__render_pass, 0, &buffer_binding, 1);
	SDL_BindGPUFragmentSamplers(rose__render_pass, 0, &sampler_binding, 1);
	SDL_PushGPUVertexUniformData(rose__command_buffer, 0, &uniforms, sizeof(uniforms));
	SDL_DrawGPUPrimitives(rose__render_pass, count, 1, 0, 0);
}

static SDL_GPUTransferBuffer* rose__transfer_create(const uint32_t size)
{
	const SDL_GPUTransferBufferCreateInfo transfer_info = {
		.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD,
		.size = size,
	};
	
	SDL_GPUTransferBuffer* transfer;
	SDL_CHECK(transfer = SDL_CreateGPUTransferBuffer(rose__device, &transfer_info));
	
	return transfer;
}

static void rose__transfer_write(SDL_GPUTransferBuffer* transfer, const void* data, const uint32_t size, const bool cycle)
{
	void* mapped;
	SDL_CHECK(mapped = SDL_MapGPUTransferBuffer(rose__device, transfer, cycle));
	memcpy(mapped, data, size);
	SDL_UnmapGPUTransferBuffer(rose__device, transfer);
}

static void rose__transfer_write_pixels(SDL_GPUTransferBuffer* transfer, const uint32_t* pixels, const size_t count)
{
	uint32_t* mapped;
	SDL_CHECK(mapped = SDL_MapGPUTransferBuffer(rose__device, transfer, false));
	
	for (size_t i = 0; i < count; i++) {
		const uint32_t pixel = pixels[i];
		const uint32_t alpha = pixel >> 24;
		const uint32_t red   = ((pixel & 0xFF) * alpha + 127) / 255;
		const uint32_t green = (((pixel >> 8) & 0xFF) * alpha + 127) / 255;
		const uint32_t blue  = (((pixel >> 16) & 0xFF) * alpha + 127) / 255;
		
		mapped[i] = red | (green << 8) | (blue << 16) | (alpha << 24);
	}
	
	SDL_UnmapGPUTransferBuffer(rose__device, transfer);
}

