
/*
 *   Source [gpu.c]
 */

#include "gpu.h"
#include "memory.h"
#include <assert.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef NDEBUG
constexpr static bool GPU_IS_DEBUG = false;
#else
constexpr static bool GPU_IS_DEBUG = true;
#endif

constexpr static uint32_t GPU_MINIMIZED_DELAY = 10u;
constexpr static uint32_t GPU_UPLOAD_SIZE = 1024u * 1024u;
constexpr static uint32_t GPU_LINE_CORNERS = 4u;
constexpr static size_t GPU_PATH_SIZE = 1024u;
constexpr static SDL_GPUTextureFormat GPU_TEXTURE_FORMAT = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
constexpr static float GPU_MIP_MAXIMUM = 1000.0f;

typedef struct {
	GPU_Matrix camera;
	float detail_scale;
	float detail_strength;
} gpu_triangle_uniforms;

typedef struct {
	GPU_Matrix camera;
	MATHS_Color color;
	float edge;
} gpu_letter_uniforms;

typedef struct {
	GPU_Matrix camera;
	MATHS_Vec2 window;
} gpu_line_uniforms;

typedef struct {
	const char* name;
	uint32_t texture_count;
	uint32_t buffer_count;
	uint32_t item_size;
	SDL_GPUVertexInputRate item_rate;
	const SDL_GPUVertexAttribute* attributes;
	uint32_t attribute_count;
	SDL_GPUPrimitiveType primitive;
	SDL_GPUTextureFormat target;
	SDL_GPUBlendOp blend;
} gpu_pipeline_options;

struct GPU {
	SDL_Window* window;
	SDL_GPUDevice* device;
	SDL_GPUGraphicsPipeline* triangle_pipeline;
	SDL_GPUGraphicsPipeline* letter_pipeline;
	SDL_GPUGraphicsPipeline* line_pipeline;
	SDL_GPUSampler* sharp_sampler;
	SDL_GPUSampler* smooth_sampler;
	SDL_GPUSampler* detail_sampler;
	SDL_GPUTransferBuffer* upload_buffer;
	SDL_GPUCommandBuffer* commands;
	SDL_GPUTexture* screen;
	SDL_GPURenderPass* pass;
	GPU_Texture* line_layer;
	GPU_Buffer* line_layer_box;
	MATHS_Vec2 size;
	uint32_t texture_count;
	uint32_t buffer_count;
};

struct GPU_Texture {
	GPU* gpu;
	SDL_GPUTexture* handle;
	uint32_t width;
	uint32_t height;
	bool is_smooth;
};

struct GPU_Buffer {
	GPU* gpu;
	SDL_GPUBuffer* handle;
	uint32_t item_size;
	uint32_t count;
	uint32_t capacity;
};

static void gpu_check(bool, const char*);
static SDL_GPUShader* gpu_create_shader(const GPU*, const char*, const char*, SDL_GPUShaderCreateInfo);
static SDL_GPUGraphicsPipeline* gpu_create_pipeline(const GPU*, gpu_pipeline_options);
static SDL_GPUGraphicsPipeline* gpu_create_triangle_pipeline(const GPU*);
static SDL_GPUGraphicsPipeline* gpu_create_letter_pipeline(const GPU*);
static SDL_GPUGraphicsPipeline* gpu_create_line_pipeline(const GPU*);
static SDL_GPUSampler* gpu_create_sampler(const GPU*, SDL_GPUFilter, SDL_GPUFilter, SDL_GPUSamplerAddressMode);
static SDL_GPUCommandBuffer* gpu_start_commands(const GPU*);
static SDL_GPURenderPass* gpu_start_pass(const GPU*, SDL_GPUTexture*, SDL_GPULoadOp, MATHS_Color);
static void gpu_fit_line_layer(GPU*);
static SDL_GPUTransferBuffer* gpu_create_transfer(const GPU*, uint32_t);
static void* gpu_map_transfer(const GPU*, SDL_GPUTransferBuffer*);
static uint32_t gpu_premultiplied(uint32_t);

/*
 *   API
 */

GPU* GPU_Create(SDL_Window* const window)
{
	GPU* const gpu = MEMORY_CREATE(GPU, 1);
	int width = 0, height = 0;
	gpu_check(window != nullptr, "opening the window");
	gpu->window = window;
	gpu_check(SDL_GetWindowSizeInPixels(window, &width, &height), "reading the window size");
	gpu->size = (MATHS_Vec2) { .x = (float)width, .y = (float)height };
	gpu->device = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV, GPU_IS_DEBUG, nullptr);
	gpu_check(gpu->device != nullptr, "opening the graphics card");
	gpu_check(SDL_ClaimWindowForGPUDevice(gpu->device, gpu->window), "connecting the graphics card to the window");
	gpu->triangle_pipeline = gpu_create_triangle_pipeline(gpu);
	gpu->letter_pipeline = gpu_create_letter_pipeline(gpu);
	gpu->line_pipeline = gpu_create_line_pipeline(gpu);
	gpu->upload_buffer = gpu_create_transfer(gpu, GPU_UPLOAD_SIZE);
	gpu->sharp_sampler = gpu_create_sampler(gpu, SDL_GPU_FILTER_NEAREST, SDL_GPU_FILTER_NEAREST, SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE);
	gpu->smooth_sampler = gpu_create_sampler(gpu, SDL_GPU_FILTER_LINEAR, SDL_GPU_FILTER_LINEAR, SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE);
	gpu->detail_sampler = gpu_create_sampler(gpu, SDL_GPU_FILTER_LINEAR, SDL_GPU_FILTER_NEAREST, SDL_GPU_SAMPLERADDRESSMODE_REPEAT);
	gpu->line_layer_box = GPU_BufferCreate(gpu, sizeof(GPU_Vertex));
	return gpu;
}

void GPU_Destroy(GPU* const gpu)
{
	if (gpu == nullptr) {
		return;
	}
	
	GPU_TextureDestroy(gpu->line_layer);
	GPU_BufferDestroy(gpu->line_layer_box);
	
	if (gpu->texture_count > 0 || gpu->buffer_count > 0) {
		fprintf(stderr, "%u textures and %u buffers were never destroyed\n", gpu->texture_count, gpu->buffer_count);
	}
	
	SDL_WaitForGPUIdle(gpu->device);
	SDL_ReleaseGPUGraphicsPipeline(gpu->device, gpu->triangle_pipeline);
	SDL_ReleaseGPUGraphicsPipeline(gpu->device, gpu->letter_pipeline);
	SDL_ReleaseGPUGraphicsPipeline(gpu->device, gpu->line_pipeline);
	SDL_ReleaseGPUTransferBuffer(gpu->device, gpu->upload_buffer);
	SDL_ReleaseGPUSampler(gpu->device, gpu->sharp_sampler);
	SDL_ReleaseGPUSampler(gpu->device, gpu->smooth_sampler);
	SDL_ReleaseGPUSampler(gpu->device, gpu->detail_sampler);
	SDL_ReleaseWindowFromGPUDevice(gpu->device, gpu->window);
	SDL_DestroyGPUDevice(gpu->device);
	free(gpu);
}

void GPU_FrameBegin(GPU* const gpu, const MATHS_Color color)
{
	uint32_t width = 0, height = 0;
	gpu->commands = gpu_start_commands(gpu);
	gpu_check(SDL_WaitAndAcquireGPUSwapchainTexture(gpu->commands, gpu->window, &gpu->screen, &width, &height), "starting a frame");
	
	if (gpu->screen == nullptr) {
		SDL_Delay(GPU_MINIMIZED_DELAY);
	}
	
	else {
		gpu->pass = gpu_start_pass(gpu, gpu->screen, SDL_GPU_LOADOP_CLEAR, color);
		gpu->size = (MATHS_Vec2) { .x = (float)width, .y = (float)height };
	}
}

void GPU_FrameEnd(GPU* const gpu)
{
	if (gpu->pass != nullptr) {
		SDL_EndGPURenderPass(gpu->pass);
		gpu->pass = nullptr;
	}
	
	gpu_check(SDL_SubmitGPUCommandBuffer(gpu->commands), "finishing a frame");
	gpu->commands = nullptr;
}

MATHS_Vec2 GPU_FrameSize(const GPU* const gpu)
{
	return gpu->size;
}

GPU_Matrix GPU_FlatCamera(const GPU* const gpu, const MATHS_Vec2 position, const float scale)
{
	const MATHS_Vec2 size = gpu->size;
	return (GPU_Matrix) {
		.m = {
			2.0f * scale / size.x, 0.0f, 0.0f, 0.0f,
			0.0f, -2.0f * scale / size.y, 0.0f, 0.0f,
			0.0f, 0.0f, 1.0f, 0.0f,
			2.0f * position.x / size.x - 1.0f, 1.0f - 2.0f * position.y / size.y, 0.0f, 1.0f,
		},
	};
}

GPU_Texture* GPU_TextureCreate(GPU* const gpu, const uint32_t width, const uint32_t height, const bool is_smooth)
{
	GPU_Texture* const texture = MEMORY_CREATE(GPU_Texture, 1);
	const SDL_GPUTextureCreateInfo info = {
		.type = SDL_GPU_TEXTURETYPE_2D,
		.format = GPU_TEXTURE_FORMAT,
		.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_COLOR_TARGET,
		.width = width,
		.height = height,
		.layer_count_or_depth = 1,
		.num_levels = is_smooth ? (uint32_t)SDL_MostSignificantBitIndex32((width < height) ? width : height) + 1u : 1u,
	};
	texture->gpu = gpu;
	texture->handle = SDL_CreateGPUTexture(gpu->device, &info);
	texture->width = width;
	texture->height = height;
	texture->is_smooth = is_smooth;
	gpu_check(texture->handle != nullptr, "creating a texture");
	gpu->texture_count++;
	return texture;
}

void GPU_TextureDestroy(GPU_Texture* const texture)
{
	if (texture == nullptr) {
		return;
	}
	
	SDL_ReleaseGPUTexture(texture->gpu->device, texture->handle);
	texture->gpu->texture_count--;
	free(texture);
}

void GPU_TextureUpdate(GPU_Texture* const texture, const uint32_t* const pixels)
{
	const GPU* const gpu = texture->gpu;
	const uint32_t count = texture->width * texture->height;
	SDL_GPUTransferBuffer* const transfer = gpu_create_transfer(gpu, count * (uint32_t)sizeof(*pixels));
	uint32_t* const mapped = (uint32_t*)gpu_map_transfer(gpu, transfer);
	const SDL_GPUTextureTransferInfo source = { .transfer_buffer = transfer };
	const SDL_GPUTextureRegion target = { .texture = texture->handle, .w = texture->width, .h = texture->height, .d = 1 };
	SDL_GPUCommandBuffer* const commands = gpu_start_commands(gpu);
	SDL_GPUCopyPass* const pass = SDL_BeginGPUCopyPass(commands);
	uint32_t i = 0;
	
	for (i = 0; i < count; i++) {
		mapped[i] = gpu_premultiplied(pixels[i]);
	}
	
	SDL_UnmapGPUTransferBuffer(gpu->device, transfer);
	SDL_UploadToGPUTexture(pass, &source, &target, true);
	SDL_EndGPUCopyPass(pass);
	
	if (texture->is_smooth) {
		SDL_GenerateMipmapsForGPUTexture(commands, texture->handle);
	}
	
	gpu_check(SDL_SubmitGPUCommandBuffer(commands), "sending a texture to the graphics card");
	SDL_ReleaseGPUTransferBuffer(gpu->device, transfer);
}

GPU_Buffer* GPU_BufferCreate(GPU* const gpu, const uint32_t item_size)
{
	GPU_Buffer* const buffer = MEMORY_CREATE(GPU_Buffer, 1);
	buffer->gpu = gpu;
	buffer->item_size = item_size;
	gpu->buffer_count++;
	return buffer;
}

void GPU_BufferDestroy(GPU_Buffer* const buffer)
{
	if (buffer == nullptr) {
		return;
	}
	
	SDL_ReleaseGPUBuffer(buffer->gpu->device, buffer->handle);
	buffer->gpu->buffer_count--;
	free(buffer);
}

void GPU_BufferUpdate(GPU_Buffer* const buffer, const void* const items, const uint32_t count)
{
	const GPU* const gpu = buffer->gpu;
	const uint32_t size = count * buffer->item_size;
	const bool is_large = size > GPU_UPLOAD_SIZE;
	SDL_GPUTransferBuffer* transfer = nullptr;
	SDL_GPUCommandBuffer* commands = nullptr;
	SDL_GPUCopyPass* pass = nullptr;
	assert(count <= UINT32_MAX / 2u / buffer->item_size);
	buffer->count = count;
	
	if (count == 0) {
		return;
	}
	
	if (count > buffer->capacity) {
		const uint32_t capacity = (count > buffer->capacity * 2u) ? count : (buffer->capacity * 2u);
		const SDL_GPUBufferCreateInfo info = {
			.usage = SDL_GPU_BUFFERUSAGE_VERTEX | SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ,
			.size = capacity * buffer->item_size,
		};
		SDL_ReleaseGPUBuffer(gpu->device, buffer->handle);
		buffer->handle = SDL_CreateGPUBuffer(gpu->device, &info);
		buffer->capacity = capacity;
		gpu_check(buffer->handle != nullptr, "creating a buffer");
	}
	
	transfer = is_large ? gpu_create_transfer(gpu, size) : gpu->upload_buffer;
	memcpy(gpu_map_transfer(gpu, transfer), items, size);
	SDL_UnmapGPUTransferBuffer(gpu->device, transfer);
	commands = gpu_start_commands(gpu);
	pass = SDL_BeginGPUCopyPass(commands);
	SDL_UploadToGPUBuffer(pass, &(SDL_GPUTransferBufferLocation) { .transfer_buffer = transfer },
		&(SDL_GPUBufferRegion) { .buffer = buffer->handle, .size = size }, true);
	SDL_EndGPUCopyPass(pass);
	gpu_check(SDL_SubmitGPUCommandBuffer(commands), "sending a buffer to the graphics card");
	
	if (is_large) {
		SDL_ReleaseGPUTransferBuffer(gpu->device, transfer);
	}
}

void GPU_TrianglesDraw(const GPU_Buffer* const vertices, const GPU_DrawOptions options)
{
	const GPU* const gpu = vertices->gpu;
	const SDL_GPUBufferBinding binding = { .buffer = vertices->handle };
	const bool has_detail = options.detail != nullptr;
	const SDL_GPUTextureSamplerBinding images[] = {
		{ .texture = options.texture->handle, .sampler = options.texture->is_smooth ? gpu->smooth_sampler : gpu->sharp_sampler },
		{ .texture = has_detail ? options.detail->handle : options.texture->handle, .sampler = gpu->detail_sampler },
	};
	const gpu_triangle_uniforms uniforms = {
		.camera = options.camera,
		.detail_scale = has_detail ? (1.0f / options.detail_size) : 0.0f,
		.detail_strength = has_detail ? options.detail_strength : 0.0f,
	};
	
	if (gpu->pass == nullptr || vertices->count == 0) {
		return;
	}
	
	SDL_BindGPUGraphicsPipeline(gpu->pass, gpu->triangle_pipeline);
	SDL_BindGPUVertexBuffers(gpu->pass, 0, &binding, 1);
	SDL_BindGPUFragmentSamplers(gpu->pass, 0, images, SDL_arraysize(images));
	SDL_PushGPUVertexUniformData(gpu->commands, 0, &uniforms, sizeof(uniforms));
	SDL_DrawGPUPrimitives(gpu->pass, vertices->count, 1, 0, 0);
}

void GPU_LettersDraw(const GPU_Buffer* const vertices, const GPU_LetterOptions options)
{
	const GPU* const gpu = vertices->gpu;
	const SDL_GPUBufferBinding binding = { .buffer = vertices->handle };
	const SDL_GPUTextureSamplerBinding image = { .texture = options.texture->handle, .sampler = gpu->smooth_sampler };
	const gpu_letter_uniforms uniforms = {
		.camera = options.camera,
		.color = options.color,
		.edge = options.edge,
	};
	
	if (gpu->pass == nullptr || vertices->count == 0) {
		return;
	}
	
	SDL_BindGPUGraphicsPipeline(gpu->pass, gpu->letter_pipeline);
	SDL_BindGPUVertexBuffers(gpu->pass, 0, &binding, 1);
	SDL_BindGPUFragmentSamplers(gpu->pass, 0, &image, 1);
	SDL_PushGPUVertexUniformData(gpu->commands, 0, &uniforms, sizeof(uniforms));
	SDL_DrawGPUPrimitives(gpu->pass, vertices->count, 1, 0, 0);
}

void GPU_LinesBegin(GPU* const gpu, const GPU_Buffer* const styles, const GPU_Matrix camera)
{
	const gpu_line_uniforms uniforms = { .camera = camera, .window = gpu->size };
	
	if (gpu->pass == nullptr) {
		return;
	}
	
	gpu_fit_line_layer(gpu);
	SDL_EndGPURenderPass(gpu->pass);
	gpu->pass = gpu_start_pass(gpu, gpu->line_layer->handle, SDL_GPU_LOADOP_CLEAR, (MATHS_Color) { .a = 0.0f });
	SDL_BindGPUGraphicsPipeline(gpu->pass, gpu->line_pipeline);
	SDL_BindGPUVertexStorageBuffers(gpu->pass, 0, &styles->handle, 1);
	SDL_PushGPUVertexUniformData(gpu->commands, 0, &uniforms, sizeof(uniforms));
}

void GPU_LinesDraw(const GPU_Buffer* const lines)
{
	const GPU* const gpu = lines->gpu;
	const SDL_GPUBufferBinding binding = { .buffer = lines->handle };
	
	if (gpu->pass == nullptr || lines->count == 0) {
		return;
	}
	
	SDL_BindGPUVertexBuffers(gpu->pass, 0, &binding, 1);
	SDL_DrawGPUPrimitives(gpu->pass, GPU_LINE_CORNERS, lines->count, 0, 0);
}

void GPU_LinesEnd(GPU* const gpu)
{
	if (gpu->pass == nullptr) {
		return;
	}
	
	SDL_EndGPURenderPass(gpu->pass);
	gpu->pass = gpu_start_pass(gpu, gpu->screen, SDL_GPU_LOADOP_LOAD, MATHS_COLOR_BLACK);
	GPU_TrianglesDraw(gpu->line_layer_box, (GPU_DrawOptions) {
		.texture = gpu->line_layer,
		.camera = GPU_FlatCamera(gpu, (MATHS_Vec2) { .x = 0.0f }, 1.0f),
	});
}

/*
 *   Internal
 */

static void gpu_check(const bool succeeded, const char* const action)
{
	if (!succeeded) {
		fprintf(stderr, "%s failed: %s\n", action, SDL_GetError());
		exit(EXIT_FAILURE);
	}
}

static SDL_GPUShader* gpu_create_shader(const GPU* const gpu, const char* const name, const char* const ending,
	SDL_GPUShaderCreateInfo info)
{
	char path[GPU_PATH_SIZE] = { 0 };
	void* code = nullptr;
	SDL_GPUShader* shader = nullptr;
	snprintf(path, sizeof(path), "%sshaders/%s.%s.spv", SDL_GetBasePath(), name, ending);
	code = SDL_LoadFile(path, &info.code_size);
	gpu_check(code != nullptr, "loading a shader");
	info.code = (const uint8_t*)code;
	info.entrypoint = "main";
	info.format = SDL_GPU_SHADERFORMAT_SPIRV;
	shader = SDL_CreateGPUShader(gpu->device, &info);
	gpu_check(shader != nullptr, "creating a shader");
	SDL_free(code);
	return shader;
}

static SDL_GPUGraphicsPipeline* gpu_create_pipeline(const GPU* const gpu, const gpu_pipeline_options options)
{
	SDL_GPUShader* const vertex_shader = gpu_create_shader(gpu, options.name, "vert", (SDL_GPUShaderCreateInfo) {
		.stage = SDL_GPU_SHADERSTAGE_VERTEX,
		.num_storage_buffers = options.buffer_count,
		.num_uniform_buffers = 1,
	});
	SDL_GPUShader* const fragment_shader = gpu_create_shader(gpu, options.name, "frag", (SDL_GPUShaderCreateInfo) {
		.stage = SDL_GPU_SHADERSTAGE_FRAGMENT,
		.num_samplers = options.texture_count,
	});
	const SDL_GPUVertexBufferDescription buffer = { .pitch = options.item_size, .input_rate = options.item_rate };
	const SDL_GPUColorTargetDescription target = {
		.format = options.target,
		.blend_state = {
			.src_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE,
			.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA,
			.color_blend_op = options.blend,
			.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE,
			.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA,
			.alpha_blend_op = options.blend,
			.enable_blend = true,
		},
	};
	SDL_GPUGraphicsPipeline* const pipeline = SDL_CreateGPUGraphicsPipeline(gpu->device, &(SDL_GPUGraphicsPipelineCreateInfo) {
		.vertex_shader = vertex_shader,
		.fragment_shader = fragment_shader,
		.vertex_input_state = {
			.vertex_buffer_descriptions = &buffer,
			.num_vertex_buffers = 1,
			.vertex_attributes = options.attributes,
			.num_vertex_attributes = options.attribute_count,
		},
		.primitive_type = options.primitive,
		.target_info = { .color_target_descriptions = &target, .num_color_targets = 1 },
	});
	gpu_check(pipeline != nullptr, "creating a pipeline");
	SDL_ReleaseGPUShader(gpu->device, vertex_shader);
	SDL_ReleaseGPUShader(gpu->device, fragment_shader);
	return pipeline;
}

static SDL_GPUGraphicsPipeline* gpu_create_triangle_pipeline(const GPU* const gpu)
{
	constexpr static SDL_GPUVertexAttribute attributes[] = {
		{ .location = 0, .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, .offset = offsetof(GPU_Vertex, position) },
		{ .location = 1, .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, .offset = offsetof(GPU_Vertex, texcoords) },
		{ .location = 2, .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, .offset = offsetof(GPU_Vertex, color) },
	};
	return gpu_create_pipeline(gpu, (gpu_pipeline_options) {
		.name = "triangles",
		.texture_count = 2,
		.item_size = sizeof(GPU_Vertex),
		.item_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX,
		.attributes = attributes,
		.attribute_count = SDL_arraysize(attributes),
		.primitive = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST,
		.target = SDL_GetGPUSwapchainTextureFormat(gpu->device, gpu->window),
		.blend = SDL_GPU_BLENDOP_ADD,
	});
}

static SDL_GPUGraphicsPipeline* gpu_create_letter_pipeline(const GPU* const gpu)
{
	constexpr static SDL_GPUVertexAttribute attributes[] = {
		{ .location = 0, .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, .offset = offsetof(GPU_Vertex, position) },
		{ .location = 1, .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, .offset = offsetof(GPU_Vertex, texcoords) },
	};
	return gpu_create_pipeline(gpu, (gpu_pipeline_options) {
		.name = "letters",
		.texture_count = 1,
		.item_size = sizeof(GPU_Vertex),
		.item_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX,
		.attributes = attributes,
		.attribute_count = SDL_arraysize(attributes),
		.primitive = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST,
		.target = SDL_GetGPUSwapchainTextureFormat(gpu->device, gpu->window),
		.blend = SDL_GPU_BLENDOP_ADD,
	});
}

static SDL_GPUGraphicsPipeline* gpu_create_line_pipeline(const GPU* const gpu)
{
	constexpr static SDL_GPUVertexAttribute attributes[] = {
		{ .location = 0, .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, .offset = offsetof(GPU_Line, from) },
		{ .location = 1, .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, .offset = offsetof(GPU_Line, to) },
		{ .location = 2, .format = SDL_GPU_VERTEXELEMENTFORMAT_UINT, .offset = offsetof(GPU_Line, style) },
	};
	return gpu_create_pipeline(gpu, (gpu_pipeline_options) {
		.name = "lines",
		.buffer_count = 1,
		.item_size = sizeof(GPU_Line),
		.item_rate = SDL_GPU_VERTEXINPUTRATE_INSTANCE,
		.attributes = attributes,
		.attribute_count = SDL_arraysize(attributes),
		.primitive = SDL_GPU_PRIMITIVETYPE_TRIANGLESTRIP,
		.target = GPU_TEXTURE_FORMAT,
		.blend = SDL_GPU_BLENDOP_MAX,
	});
}

static SDL_GPUSampler* gpu_create_sampler(const GPU* const gpu, const SDL_GPUFilter shrunk, const SDL_GPUFilter enlarged,
	const SDL_GPUSamplerAddressMode edges)
{
	SDL_GPUSampler* const sampler = SDL_CreateGPUSampler(gpu->device, &(SDL_GPUSamplerCreateInfo) {
		.min_filter = shrunk,
		.mag_filter = enlarged,
		.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_LINEAR,
		.address_mode_u = edges,
		.address_mode_v = edges,
		.address_mode_w = edges,
		.max_lod = GPU_MIP_MAXIMUM,
	});
	gpu_check(sampler != nullptr, "creating a sampler");
	return sampler;
}

static SDL_GPUCommandBuffer* gpu_start_commands(const GPU* const gpu)
{
	SDL_GPUCommandBuffer* const commands = SDL_AcquireGPUCommandBuffer(gpu->device);
	gpu_check(commands != nullptr, "talking to the graphics card");
	return commands;
}

static SDL_GPURenderPass* gpu_start_pass(const GPU* const gpu, SDL_GPUTexture* const texture, const SDL_GPULoadOp load,
	const MATHS_Color color)
{
	SDL_GPURenderPass* const pass = SDL_BeginGPURenderPass(gpu->commands, &(SDL_GPUColorTargetInfo) {
		.texture = texture,
		.clear_color = { .r = color.r, .g = color.g, .b = color.b, .a = color.a },
		.load_op = load,
		.store_op = SDL_GPU_STOREOP_STORE,
	}, 1, nullptr);
	gpu_check(pass != nullptr, "starting to draw");
	return pass;
}

static void gpu_fit_line_layer(GPU* const gpu)
{
	const uint32_t width = (uint32_t)gpu->size.x, height = (uint32_t)gpu->size.y;
	GPU_Vertex vertices[GPU_QUAD_SIZE] = { 0 };
	uint32_t i = 0;
	
	if (gpu->line_layer != nullptr && gpu->line_layer->width == width && gpu->line_layer->height == height) {
		return;
	}
	
	for (i = 0; i < GPU_QUAD_SIZE; i++) {
		vertices[i] = (GPU_Vertex) {
			.position = { .x = GPU_QUAD[i].x * gpu->size.x, .y = GPU_QUAD[i].y * gpu->size.y },
			.texcoords = GPU_QUAD[i],
			.color = MATHS_COLOR_WHITE,
		};
	}
	
	GPU_TextureDestroy(gpu->line_layer);
	gpu->line_layer = GPU_TextureCreate(gpu, width, height, false);
	GPU_BufferUpdate(gpu->line_layer_box, vertices, GPU_QUAD_SIZE);
}

static SDL_GPUTransferBuffer* gpu_create_transfer(const GPU* const gpu, const uint32_t size)
{
	const SDL_GPUTransferBufferCreateInfo info = { .usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, .size = size };
	SDL_GPUTransferBuffer* const transfer = SDL_CreateGPUTransferBuffer(gpu->device, &info);
	gpu_check(transfer != nullptr, "creating an upload buffer");
	return transfer;
}

static void* gpu_map_transfer(const GPU* const gpu, SDL_GPUTransferBuffer* const transfer)
{
	void* const mapped = SDL_MapGPUTransferBuffer(gpu->device, transfer, true);
	gpu_check(mapped != nullptr, "filling an upload buffer");
	return mapped;
}

static uint32_t gpu_premultiplied(const uint32_t pixel)
{
	const uint32_t alpha = pixel >> 24;
	const uint32_t red = ((pixel & 0xFFu) * alpha + 127u) / 255u;
	const uint32_t green = ((pixel >> 8 & 0xFFu) * alpha + 127u) / 255u;
	const uint32_t blue = ((pixel >> 16 & 0xFFu) * alpha + 127u) / 255u;
	return red | green << 8 | blue << 16 | alpha << 24;
}

