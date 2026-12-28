
/*
 *   Source [engine.c]
 */

#include "engine.h"
#include <assert.h>
#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef NDEBUG
static constexpr bool ENGINE_IS_DEBUG = false;
#else
static constexpr bool ENGINE_IS_DEBUG = true;
#endif

static constexpr int ENGINE_WINDOW_MINIMUM = 32;
static constexpr uint32_t ENGINE_MINIMIZED_DELAY = 10u;
static constexpr uint32_t ENGINE_INITIAL_CAPACITY = 16u;
static constexpr uint32_t ENGINE_UPLOAD_SIZE = 1024u * 1024u;
static constexpr size_t ENGINE_PATH_SIZE = 1024u;
static constexpr uint64_t ENGINE_FPS_INTERVAL = SDL_NS_PER_SECOND / 2u;
static constexpr float ENGINE_MIP_MAXIMUM = 1000.0f;
static constexpr float ENGINE_LENGTH_MINIMUM = 1e-8f;

typedef struct {
	ENGINE_Vec2 position;
	ENGINE_Vec2 velocity;
	float scroll;
	SDL_MouseButtonFlags held;
	SDL_MouseButtonFlags pressed;
	SDL_MouseButtonFlags released;
} engine_mouse;

struct ENGINE {
	SDL_Window* window;
	SDL_GPUDevice* device;
	SDL_GPUGraphicsPipeline* pipelines[ENGINE_PRIMITIVE_COUNT];
	SDL_GPUSampler* sharp_sampler;
	SDL_GPUSampler* smooth_sampler;
	SDL_GPUTransferBuffer* upload_buffer;
	SDL_GPUCommandBuffer* commands;
	SDL_GPURenderPass* pass;
	ENGINE_Vec2 size;
	bool is_open;
	engine_mouse mouse;
	const bool* keys;
	bool pressed_keys[SDL_SCANCODE_COUNT];
	struct { ENGINE_Typed* array; uint32_t count; uint32_t capacity; } typed;
	struct { uint64_t since; uint32_t frames; float rate; } fps;
	uint32_t texture_count;
	uint32_t mesh_count;
};

struct ENGINE_Texture {
	ENGINE* engine;
	SDL_GPUTexture* handle;
	uint32_t width;
	uint32_t height;
	bool is_smooth;
};

struct ENGINE_Mesh {
	ENGINE* engine;
	SDL_GPUBuffer* buffer;
	uint32_t count;
	uint32_t capacity;
};

static void* engine_allocated(void*);
static void engine_check(bool, const char*);
static SDL_GPUShader* engine_create_shader(const ENGINE*, const char*, SDL_GPUShaderStage);
static void engine_create_pipelines(ENGINE*);
static SDL_GPUSampler* engine_create_sampler(const ENGINE*, bool);
static SDL_GPUCommandBuffer* engine_start_commands(const ENGINE*);
static SDL_GPUTransferBuffer* engine_create_transfer(const ENGINE*, uint32_t);
static void* engine_map_transfer(const ENGINE*, SDL_GPUTransferBuffer*);
static uint32_t engine_premultiplied(uint32_t);
static void engine_count_frame(ENGINE*);
static void engine_read_events(ENGINE*);
static void engine_add_typed(ENGINE*, ENGINE_Typed);

/*
 *   API
 */

ENGINE* ENGINE_Create(const char* const title, const int width, const int height)
{
	ENGINE* const engine = (ENGINE*)engine_allocated(calloc(1, sizeof(*engine)));
	int pixel_width = 0, pixel_height = 0;
	engine_check(SDL_Init(SDL_INIT_VIDEO), "starting SDL");
	engine->window = SDL_CreateWindow(title, width, height, SDL_WINDOW_RESIZABLE);
	engine_check(engine->window != nullptr, "opening the window");
	engine_check(SDL_SetWindowMinimumSize(engine->window, ENGINE_WINDOW_MINIMUM, ENGINE_WINDOW_MINIMUM), "limiting the window size");
	engine_check(SDL_GetWindowSizeInPixels(engine->window, &pixel_width, &pixel_height), "reading the window size");
	engine->device = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV, ENGINE_IS_DEBUG, nullptr);
	engine_check(engine->device != nullptr, "opening the graphics card");
	engine_check(SDL_ClaimWindowForGPUDevice(engine->device, engine->window), "connecting the graphics card to the window");
	engine_create_pipelines(engine);
	engine->upload_buffer = engine_create_transfer(engine, ENGINE_UPLOAD_SIZE);
	engine->sharp_sampler = engine_create_sampler(engine, false);
	engine->smooth_sampler = engine_create_sampler(engine, true);
	engine->size = (ENGINE_Vec2) { .x = (float)pixel_width, .y = (float)pixel_height };
	engine->is_open = true;
	engine->keys = SDL_GetKeyboardState(nullptr);
	engine->fps.since = SDL_GetTicksNS();
	return engine;
}

void ENGINE_Destroy(ENGINE* const engine)
{
	uint32_t i = 0;
	
	if (engine == nullptr) {
		return;
	}
	
	if (engine->texture_count > 0 || engine->mesh_count > 0) {
		fprintf(stderr, "%u textures and %u meshes were never destroyed\n", engine->texture_count, engine->mesh_count);
	}
	
	SDL_WaitForGPUIdle(engine->device);
	
	for (i = 0; i < ENGINE_PRIMITIVE_COUNT; i++) {
		SDL_ReleaseGPUGraphicsPipeline(engine->device, engine->pipelines[i]);
	}
	
	SDL_ReleaseGPUTransferBuffer(engine->device, engine->upload_buffer);
	SDL_ReleaseGPUSampler(engine->device, engine->sharp_sampler);
	SDL_ReleaseGPUSampler(engine->device, engine->smooth_sampler);
	SDL_ReleaseWindowFromGPUDevice(engine->device, engine->window);
	SDL_DestroyGPUDevice(engine->device);
	SDL_DestroyWindow(engine->window);
	SDL_Quit();
	free(engine->typed.array);
	free(engine);
}

bool ENGINE_FrameBegin(ENGINE* const engine, const ENGINE_Color color)
{
	SDL_GPUTexture* screen = nullptr;
	uint32_t width = 0, height = 0;
	
	if (!engine->is_open) {
		return false;
	}
	
	engine->commands = engine_start_commands(engine);
	engine_check(SDL_WaitAndAcquireGPUSwapchainTexture(engine->commands, engine->window, &screen, &width, &height), "starting a frame");
	
	if (screen == nullptr) {
		SDL_Delay(ENGINE_MINIMIZED_DELAY);
	}
	
	else {
		const SDL_GPUColorTargetInfo target = {
			.texture = screen,
			.clear_color = { .r = color.r, .g = color.g, .b = color.b, .a = color.a },
			.load_op = SDL_GPU_LOADOP_CLEAR,
			.store_op = SDL_GPU_STOREOP_STORE,
		};
		engine->pass = SDL_BeginGPURenderPass(engine->commands, &target, 1, nullptr);
		engine_check(engine->pass != nullptr, "drawing to the window");
		engine->size = (ENGINE_Vec2) { .x = (float)width, .y = (float)height };
	}
	
	engine_count_frame(engine);
	engine_read_events(engine);
	return true;
}

void ENGINE_FrameEnd(ENGINE* const engine)
{
	if (engine->pass != nullptr) {
		SDL_EndGPURenderPass(engine->pass);
		engine->pass = nullptr;
	}
	
	engine_check(SDL_SubmitGPUCommandBuffer(engine->commands), "finishing a frame");
	engine->commands = nullptr;
}

double ENGINE_Time(void)
{
	return (double)SDL_GetTicksNS() / (double)SDL_NS_PER_SECOND;
}

SDL_Window* ENGINE_WindowHandle(const ENGINE* const engine)
{
	return engine->window;
}

ENGINE_Vec2 ENGINE_WindowSize(const ENGINE* const engine)
{
	return engine->size;
}

float ENGINE_WindowFPS(const ENGINE* const engine)
{
	return engine->fps.rate;
}

bool ENGINE_MousePressing(const ENGINE* const engine, const uint32_t button)
{
	return (engine->mouse.held & SDL_BUTTON_MASK(button)) != 0;
}

bool ENGINE_MousePressed(const ENGINE* const engine, const uint32_t button)
{
	return (engine->mouse.pressed & SDL_BUTTON_MASK(button)) != 0;
}

bool ENGINE_MouseReleased(const ENGINE* const engine, const uint32_t button)
{
	return (engine->mouse.released & SDL_BUTTON_MASK(button)) != 0;
}

ENGINE_Vec2 ENGINE_MousePosition(const ENGINE* const engine)
{
	return engine->mouse.position;
}

ENGINE_Vec2 ENGINE_MouseVelocity(const ENGINE* const engine)
{
	return engine->mouse.velocity;
}

float ENGINE_MouseScroll(const ENGINE* const engine)
{
	return engine->mouse.scroll;
}

bool ENGINE_KeyboardPressing(const ENGINE* const engine, const SDL_Scancode key)
{
	return engine->keys[key];
}

bool ENGINE_KeyboardPressed(const ENGINE* const engine, const SDL_Scancode key)
{
	return engine->pressed_keys[key];
}

const ENGINE_Typed* ENGINE_KeyboardTyped(const ENGINE* const engine, uint32_t* const out_count)
{
	*out_count = engine->typed.count;
	return engine->typed.array;
}

ENGINE_Texture* ENGINE_TextureCreate(ENGINE* const engine, const uint32_t width, const uint32_t height, const bool is_smooth)
{
	ENGINE_Texture* const texture = (ENGINE_Texture*)engine_allocated(calloc(1, sizeof(*texture)));
	const SDL_GPUTextureCreateInfo info = {
		.type = SDL_GPU_TEXTURETYPE_2D,
		.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,
		.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER | (is_smooth ? SDL_GPU_TEXTUREUSAGE_COLOR_TARGET : 0u),
		.width = width,
		.height = height,
		.layer_count_or_depth = 1,
		.num_levels = is_smooth ? (uint32_t)SDL_MostSignificantBitIndex32((width > height) ? width : height) + 1u : 1u,
	};
	texture->engine = engine;
	texture->handle = SDL_CreateGPUTexture(engine->device, &info);
	texture->width = width;
	texture->height = height;
	texture->is_smooth = is_smooth;
	engine_check(texture->handle != nullptr, "creating a texture");
	engine->texture_count++;
	return texture;
}

void ENGINE_TextureDestroy(ENGINE_Texture* const texture)
{
	if (texture == nullptr) {
		return;
	}
	
	SDL_ReleaseGPUTexture(texture->engine->device, texture->handle);
	texture->engine->texture_count--;
	free(texture);
}

void ENGINE_TextureUpdate(ENGINE_Texture* const texture, const uint32_t* const pixels)
{
	const ENGINE* const engine = texture->engine;
	const uint32_t count = texture->width * texture->height;
	SDL_GPUTransferBuffer* const transfer = engine_create_transfer(engine, count * (uint32_t)sizeof(*pixels));
	uint32_t* const mapped = (uint32_t*)engine_map_transfer(engine, transfer);
	const SDL_GPUTextureTransferInfo source = { .transfer_buffer = transfer };
	const SDL_GPUTextureRegion target = { .texture = texture->handle, .w = texture->width, .h = texture->height, .d = 1 };
	SDL_GPUCommandBuffer* const commands = engine_start_commands(engine);
	SDL_GPUCopyPass* const pass = SDL_BeginGPUCopyPass(commands);
	uint32_t i = 0;
	
	for (i = 0; i < count; i++) {
		mapped[i] = engine_premultiplied(pixels[i]);
	}
	
	SDL_UnmapGPUTransferBuffer(engine->device, transfer);
	SDL_UploadToGPUTexture(pass, &source, &target, true);
	SDL_EndGPUCopyPass(pass);
	
	if (texture->is_smooth) {
		SDL_GenerateMipmapsForGPUTexture(commands, texture->handle);
	}
	
	engine_check(SDL_SubmitGPUCommandBuffer(commands), "sending a texture to the graphics card");
	SDL_ReleaseGPUTransferBuffer(engine->device, transfer);
}

ENGINE_Mesh* ENGINE_MeshCreate(ENGINE* const engine)
{
	ENGINE_Mesh* const mesh = (ENGINE_Mesh*)engine_allocated(calloc(1, sizeof(*mesh)));
	mesh->engine = engine;
	engine->mesh_count++;
	return mesh;
}

void ENGINE_MeshDestroy(ENGINE_Mesh* const mesh)
{
	if (mesh == nullptr) {
		return;
	}
	
	SDL_ReleaseGPUBuffer(mesh->engine->device, mesh->buffer);
	mesh->engine->mesh_count--;
	free(mesh);
}

void ENGINE_MeshUpdate(ENGINE_Mesh* const mesh, const ENGINE_Vertex* const vertices, const uint32_t count)
{
	const ENGINE* const engine = mesh->engine;
	const uint32_t size = count * (uint32_t)sizeof(*vertices);
	const bool is_large = size > ENGINE_UPLOAD_SIZE;
	SDL_GPUTransferBuffer* transfer = nullptr;
	SDL_GPUCommandBuffer* commands = nullptr;
	SDL_GPUCopyPass* pass = nullptr;
	assert(count <= UINT32_MAX / 2u / sizeof(*vertices));
	mesh->count = count;
	
	if (count == 0) {
		return;
	}
	
	if (count > mesh->capacity) {
		const uint32_t capacity = (count > mesh->capacity * 2u) ? count : (mesh->capacity * 2u);
		const SDL_GPUBufferCreateInfo info = { .usage = SDL_GPU_BUFFERUSAGE_VERTEX, .size = capacity * (uint32_t)sizeof(*vertices) };
		SDL_ReleaseGPUBuffer(engine->device, mesh->buffer);
		mesh->buffer = SDL_CreateGPUBuffer(engine->device, &info);
		mesh->capacity = capacity;
		engine_check(mesh->buffer != nullptr, "creating a mesh");
	}
	
	transfer = is_large ? engine_create_transfer(engine, size) : engine->upload_buffer;
	memcpy(engine_map_transfer(engine, transfer), vertices, size);
	SDL_UnmapGPUTransferBuffer(engine->device, transfer);
	commands = engine_start_commands(engine);
	pass = SDL_BeginGPUCopyPass(commands);
	SDL_UploadToGPUBuffer(pass, &(SDL_GPUTransferBufferLocation) { .transfer_buffer = transfer },
		&(SDL_GPUBufferRegion) { .buffer = mesh->buffer, .size = size }, true);
	SDL_EndGPUCopyPass(pass);
	engine_check(SDL_SubmitGPUCommandBuffer(commands), "sending a mesh to the graphics card");
	
	if (is_large) {
		SDL_ReleaseGPUTransferBuffer(engine->device, transfer);
	}
}

void ENGINE_MeshDraw(const ENGINE_Mesh* const mesh, const ENGINE_DrawOptions options)
{
	const ENGINE* const engine = mesh->engine;
	const SDL_GPUBufferBinding vertices = { .buffer = mesh->buffer };
	const SDL_GPUTextureSamplerBinding image = {
		.texture = options.texture->handle,
		.sampler = options.texture->is_smooth ? engine->smooth_sampler : engine->sharp_sampler,
	};
	
	if (engine->pass == nullptr || mesh->count == 0) {
		return;
	}
	
	SDL_BindGPUGraphicsPipeline(engine->pass, engine->pipelines[options.primitive]);
	SDL_BindGPUVertexBuffers(engine->pass, 0, &vertices, 1);
	SDL_BindGPUFragmentSamplers(engine->pass, 0, &image, 1);
	SDL_PushGPUVertexUniformData(engine->commands, 0, &options.camera, sizeof(options.camera));
	SDL_DrawGPUPrimitives(engine->pass, mesh->count, 1, 0, 0);
}

ENGINE_Matrix ENGINE_FlatCamera(const ENGINE* const engine, const ENGINE_Vec2 position, const float scale)
{
	const ENGINE_Vec2 size = engine->size;
	return (ENGINE_Matrix) {
		.m = {
			2.0f * scale / size.x, 0.0f, 0.0f, 0.0f,
			0.0f, -2.0f * scale / size.y, 0.0f, 0.0f,
			0.0f, 0.0f, 1.0f, 0.0f,
			2.0f * position.x / size.x - 1.0f, 1.0f - 2.0f * position.y / size.y, 0.0f, 1.0f,
		},
	};
}

uint32_t ENGINE_ColorPixel(const ENGINE_Color color)
{
	const uint32_t red = (uint32_t)(ENGINE_Clamp(color.r, 0.0f, 1.0f) * 255.0f + 0.5f);
	const uint32_t green = (uint32_t)(ENGINE_Clamp(color.g, 0.0f, 1.0f) * 255.0f + 0.5f);
	const uint32_t blue = (uint32_t)(ENGINE_Clamp(color.b, 0.0f, 1.0f) * 255.0f + 0.5f);
	const uint32_t alpha = (uint32_t)(ENGINE_Clamp(color.a, 0.0f, 1.0f) * 255.0f + 0.5f);
	return red | green << 8 | blue << 16 | alpha << 24;
}

float ENGINE_Clamp(const float value, const float minimum, const float maximum)
{
	return (value < minimum) ? minimum : (value > maximum) ? maximum : value;
}

float ENGINE_Lerp(const float from, const float to, const float t)
{
	return from + (to - from) * t;
}

ENGINE_Vec2 ENGINE_Vec2Add(const ENGINE_Vec2 a, const ENGINE_Vec2 b)
{
	return (ENGINE_Vec2) { .x = a.x + b.x, .y = a.y + b.y };
}

ENGINE_Vec2 ENGINE_Vec2Sub(const ENGINE_Vec2 a, const ENGINE_Vec2 b)
{
	return (ENGINE_Vec2) { .x = a.x - b.x, .y = a.y - b.y };
}

ENGINE_Vec2 ENGINE_Vec2Scale(const ENGINE_Vec2 vec, const float scale)
{
	return (ENGINE_Vec2) { .x = vec.x * scale, .y = vec.y * scale };
}

ENGINE_Vec2 ENGINE_Vec2Lerp(const ENGINE_Vec2 from, const ENGINE_Vec2 to, const float t)
{
	return (ENGINE_Vec2) { .x = ENGINE_Lerp(from.x, to.x, t), .y = ENGINE_Lerp(from.y, to.y, t) };
}

float ENGINE_Vec2Dot(const ENGINE_Vec2 a, const ENGINE_Vec2 b)
{
	return a.x * b.x + a.y * b.y;
}

float ENGINE_Vec2Distance(const ENGINE_Vec2 a, const ENGINE_Vec2 b)
{
	const ENGINE_Vec2 between = ENGINE_Vec2Sub(a, b);
	return sqrtf(ENGINE_Vec2Dot(between, between));
}

ENGINE_Vec2 ENGINE_Vec2Normalize(const ENGINE_Vec2 vec)
{
	const float length = sqrtf(ENGINE_Vec2Dot(vec, vec));
	return ENGINE_Vec2Scale(vec, (length < ENGINE_LENGTH_MINIMUM) ? 0.0f : (1.0f / length));
}

/*
 *   Internal
 */

static void* engine_allocated(void* const memory)
{
	if (memory == nullptr) {
		fputs("out of memory\n", stderr);
		exit(EXIT_FAILURE);
	}
	
	return memory;
}

static void engine_check(const bool succeeded, const char* const action)
{
	if (!succeeded) {
		fprintf(stderr, "%s failed: %s\n", action, SDL_GetError());
		exit(EXIT_FAILURE);
	}
}

static SDL_GPUShader* engine_create_shader(const ENGINE* const engine, const char* const name, const SDL_GPUShaderStage stage)
{
	const bool is_vertex = stage == SDL_GPU_SHADERSTAGE_VERTEX;
	char path[ENGINE_PATH_SIZE] = { 0 };
	size_t size = 0;
	uint8_t* code = nullptr;
	SDL_GPUShader* shader = nullptr;
	snprintf(path, sizeof(path), "%sshaders/%s", SDL_GetBasePath(), name);
	code = (uint8_t*)SDL_LoadFile(path, &size);
	engine_check(code != nullptr, "loading a shader");
	shader = SDL_CreateGPUShader(engine->device, &(SDL_GPUShaderCreateInfo) {
		.code_size = size,
		.code = code,
		.entrypoint = "main",
		.format = SDL_GPU_SHADERFORMAT_SPIRV,
		.stage = stage,
		.num_samplers = is_vertex ? 0u : 1u,
		.num_uniform_buffers = is_vertex ? 1u : 0u,
	});
	engine_check(shader != nullptr, "creating a shader");
	SDL_free(code);
	return shader;
}

static void engine_create_pipelines(ENGINE* const engine)
{
	SDL_GPUShader* const vertex_shader = engine_create_shader(engine, "engine.vert.spv", SDL_GPU_SHADERSTAGE_VERTEX);
	SDL_GPUShader* const fragment_shader = engine_create_shader(engine, "engine.frag.spv", SDL_GPU_SHADERSTAGE_FRAGMENT);
	const SDL_GPUVertexBufferDescription buffer = { .pitch = sizeof(ENGINE_Vertex), .input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX };
	const SDL_GPUVertexAttribute attributes[] = {
		{ .location = 0, .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, .offset = offsetof(ENGINE_Vertex, position) },
		{ .location = 1, .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, .offset = offsetof(ENGINE_Vertex, texcoords) },
		{ .location = 2, .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, .offset = offsetof(ENGINE_Vertex, color) },
	};
	const SDL_GPUColorTargetDescription target = {
		.format = SDL_GetGPUSwapchainTextureFormat(engine->device, engine->window),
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
	uint32_t i = 0;
	
	for (i = 0; i < ENGINE_PRIMITIVE_COUNT; i++) {
		engine->pipelines[i] = SDL_CreateGPUGraphicsPipeline(engine->device, &(SDL_GPUGraphicsPipelineCreateInfo) {
			.vertex_shader = vertex_shader,
			.fragment_shader = fragment_shader,
			.vertex_input_state = {
				.vertex_buffer_descriptions = &buffer,
				.num_vertex_buffers = 1,
				.vertex_attributes = attributes,
				.num_vertex_attributes = SDL_arraysize(attributes),
			},
			.primitive_type = (i == ENGINE_LINES) ? SDL_GPU_PRIMITIVETYPE_LINELIST : SDL_GPU_PRIMITIVETYPE_TRIANGLELIST,
			.target_info = { .color_target_descriptions = &target, .num_color_targets = 1 },
		});
		engine_check(engine->pipelines[i] != nullptr, "creating a pipeline");
	}
	
	SDL_ReleaseGPUShader(engine->device, vertex_shader);
	SDL_ReleaseGPUShader(engine->device, fragment_shader);
}

static SDL_GPUSampler* engine_create_sampler(const ENGINE* const engine, const bool is_smooth)
{
	SDL_GPUSampler* const sampler = SDL_CreateGPUSampler(engine->device, &(SDL_GPUSamplerCreateInfo) {
		.min_filter = is_smooth ? SDL_GPU_FILTER_LINEAR : SDL_GPU_FILTER_NEAREST,
		.mag_filter = is_smooth ? SDL_GPU_FILTER_LINEAR : SDL_GPU_FILTER_NEAREST,
		.mipmap_mode = is_smooth ? SDL_GPU_SAMPLERMIPMAPMODE_LINEAR : SDL_GPU_SAMPLERMIPMAPMODE_NEAREST,
		.address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE,
		.address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE,
		.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE,
		.max_lod = ENGINE_MIP_MAXIMUM,
	});
	engine_check(sampler != nullptr, "creating a sampler");
	return sampler;
}

static SDL_GPUCommandBuffer* engine_start_commands(const ENGINE* const engine)
{
	SDL_GPUCommandBuffer* const commands = SDL_AcquireGPUCommandBuffer(engine->device);
	engine_check(commands != nullptr, "talking to the graphics card");
	return commands;
}

static SDL_GPUTransferBuffer* engine_create_transfer(const ENGINE* const engine, const uint32_t size)
{
	const SDL_GPUTransferBufferCreateInfo info = { .usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, .size = size };
	SDL_GPUTransferBuffer* const transfer = SDL_CreateGPUTransferBuffer(engine->device, &info);
	engine_check(transfer != nullptr, "creating an upload buffer");
	return transfer;
}

static void* engine_map_transfer(const ENGINE* const engine, SDL_GPUTransferBuffer* const transfer)
{
	void* const mapped = SDL_MapGPUTransferBuffer(engine->device, transfer, true);
	engine_check(mapped != nullptr, "filling an upload buffer");
	return mapped;
}

static uint32_t engine_premultiplied(const uint32_t pixel)
{
	const uint32_t alpha = pixel >> 24;
	const uint32_t red = ((pixel & 0xFFu) * alpha + 127u) / 255u;
	const uint32_t green = ((pixel >> 8 & 0xFFu) * alpha + 127u) / 255u;
	const uint32_t blue = ((pixel >> 16 & 0xFFu) * alpha + 127u) / 255u;
	return red | green << 8 | blue << 16 | alpha << 24;
}

static void engine_count_frame(ENGINE* const engine)
{
	const uint64_t now = SDL_GetTicksNS();
	const uint64_t passed = now - engine->fps.since;
	engine->fps.frames++;
	
	if (passed >= ENGINE_FPS_INTERVAL) {
		engine->fps.rate = (float)((double)engine->fps.frames * (double)SDL_NS_PER_SECOND / (double)passed);
		engine->fps.since = now;
		engine->fps.frames = 0;
	}
}

static void engine_read_events(ENGINE* const engine)
{
	SDL_Event event = { .type = SDL_EVENT_FIRST };
	engine->mouse = (engine_mouse) { .scroll = 0.0f };
	engine->typed.count = 0;
	memset(engine->pressed_keys, 0, sizeof(engine->pressed_keys));
	
	while (SDL_PollEvent(&event)) {
		switch (event.type) {
			case (SDL_EVENT_QUIT):
			case (SDL_EVENT_WINDOW_CLOSE_REQUESTED): {
				engine->is_open = false;
			} break;
			
			case (SDL_EVENT_KEY_DOWN): {
				engine->pressed_keys[event.key.scancode] |= !event.key.repeat;
				engine_add_typed(engine, (ENGINE_Typed) {
					.key = event.key.key,
					.is_control = (event.key.mod & SDL_KMOD_CTRL) != 0,
					.is_shift = (event.key.mod & SDL_KMOD_SHIFT) != 0,
				});
			} break;
			
			case (SDL_EVENT_TEXT_INPUT): {
				ENGINE_Typed typed = { .key = SDLK_UNKNOWN };
				snprintf(typed.text, sizeof(typed.text), "%s", event.text.text);
				engine_add_typed(engine, typed);
			} break;
			
			case (SDL_EVENT_MOUSE_BUTTON_DOWN): {
				engine->mouse.pressed |= SDL_BUTTON_MASK(event.button.button);
			} break;
			
			case (SDL_EVENT_MOUSE_BUTTON_UP): {
				engine->mouse.released |= SDL_BUTTON_MASK(event.button.button);
			} break;
			
			case (SDL_EVENT_MOUSE_WHEEL): {
				engine->mouse.scroll += (event.wheel.direction == SDL_MOUSEWHEEL_FLIPPED) ? -event.wheel.y : event.wheel.y;
			} break;
			
			case (SDL_EVENT_MOUSE_MOTION): {
				engine->mouse.velocity = ENGINE_Vec2Add(engine->mouse.velocity, (ENGINE_Vec2) { .x = event.motion.xrel, .y = event.motion.yrel });
			} break;
			
			default: break;
		}
	}
	
	engine->mouse.held = SDL_GetMouseState(&engine->mouse.position.x, &engine->mouse.position.y);
}

static void engine_add_typed(ENGINE* const engine, const ENGINE_Typed typed)
{
	if (engine->typed.count == engine->typed.capacity) {
		engine->typed.capacity = engine->typed.capacity * 2u + ENGINE_INITIAL_CAPACITY;
		engine->typed.array = (ENGINE_Typed*)engine_allocated(realloc(engine->typed.array, engine->typed.capacity * sizeof(typed)));
	}
	
	engine->typed.array[engine->typed.count] = typed;
	engine->typed.count++;
}

