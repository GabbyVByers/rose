
/*
 *   Source [rose.c]
 */

#include "rose_internal.h"

void ROSE_Init(const char* title, unsigned width, unsigned height)
{
	ROSE_CHECK_ALIVE(false);
	
	ROSE_ASSERT(title != nullptr);
	ROSE_ASSERT(width != 0 && width <= INT_MAX);
	ROSE_ASSERT(height != 0 && height <= INT_MAX);
	
	#ifdef ROSE_DEBUG
	constexpr bool debug_mode = true;
	#else
	constexpr bool debug_mode = false;
	#endif
	
	constexpr unsigned min = ROSE_MIN_SCREEN_SIZE;
	width  = (width  < min) ? (min) : (width);
	height = (height < min) ? (min) : (height);
	
	SDL_CHECK(SDL_Init(SDL_INIT_VIDEO));
	SDL_CHECK(rose__window = SDL_CreateWindow(title, (int)width, (int)height, SDL_WINDOW_RESIZABLE));
	SDL_CHECK(SDL_SetWindowMinimumSize(rose__window, (int)min, (int)min));
	SDL_CHECK(rose__device = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV, debug_mode, nullptr));
	SDL_CHECK(SDL_ClaimWindowForGPUDevice(rose__device, rose__window));
	
	int screen_width;
	int screen_height;
	SDL_CHECK(SDL_GetWindowSizeInPixels(rose__window, &screen_width, &screen_height));
	
	rose__swapchain_width = (uint32_t)screen_width;
	rose__swapchain_height = (uint32_t)screen_height;
	
	constexpr SDL_GPUTextureFormat depth_formats[] = {
		SDL_GPU_TEXTUREFORMAT_D32_FLOAT,
		SDL_GPU_TEXTUREFORMAT_D24_UNORM,
	};
	
	rose__depth_format = SDL_GPU_TEXTUREFORMAT_D16_UNORM;
	
	for (unsigned i = 0; i < SDL_arraysize(depth_formats); i++) {
		if (SDL_GPUTextureSupportsFormat(rose__device, depth_formats[i], SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET)) {
			rose__depth_format = depth_formats[i];
			break;
		}
	}
	
	ROSE__PipelinesCreate();
	
	constexpr SDL_GPUFilter filters[ROSE_FILTER_COUNT] = {
		[ROSE_FILTER_NEAREST] = SDL_GPU_FILTER_NEAREST,
		[ROSE_FILTER_LINEAR]  = SDL_GPU_FILTER_LINEAR,
	};
	
	constexpr SDL_GPUSamplerMipmapMode mipmap_modes[ROSE_FILTER_COUNT] = {
		[ROSE_FILTER_NEAREST] = SDL_GPU_SAMPLERMIPMAPMODE_NEAREST,
		[ROSE_FILTER_LINEAR]  = SDL_GPU_SAMPLERMIPMAPMODE_LINEAR,
	};
	
	constexpr SDL_GPUSamplerAddressMode address_modes[ROSE_WRAP_COUNT] = {
		[ROSE_WRAP_CLAMP]  = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE,
		[ROSE_WRAP_REPEAT] = SDL_GPU_SAMPLERADDRESSMODE_REPEAT,
	};
	
	for (unsigned filter = 0; filter < ROSE_FILTER_COUNT; filter++) {
		for (unsigned wrap = 0; wrap < ROSE_WRAP_COUNT; wrap++) {
			const SDL_GPUSamplerCreateInfo sampler_info = {
				.min_filter     = filters[filter],
				.mag_filter     = filters[filter],
				.mipmap_mode    = mipmap_modes[filter],
				.address_mode_u = address_modes[wrap],
				.address_mode_v = address_modes[wrap],
				.address_mode_w = address_modes[wrap],
				.max_lod        = ROSE_SAMPLER_MAX_LOD,
			};
			
			SDL_CHECK(rose__samplers[filter][wrap] = SDL_CreateGPUSampler(rose__device, &sampler_info));
		}
	}
	
	static constexpr uint32_t white = 0xFFFF'FFFFu;
	rose__white_texture = ROSE__TextureCreate(&white, 1, 1, false);
	
	static constexpr ROSE_Vertex2D quad[ROSE_VERTICES_PER_QUAD] = {
		{ .position = { .x = 0.0f, .y = 0.0f }, .texcoords = { .x = 0.0f, .y = 0.0f }, .color = ROSE_COLOR_WHITE },
		{ .position = { .x = 1.0f, .y = 0.0f }, .texcoords = { .x = 1.0f, .y = 0.0f }, .color = ROSE_COLOR_WHITE },
		{ .position = { .x = 1.0f, .y = 1.0f }, .texcoords = { .x = 1.0f, .y = 1.0f }, .color = ROSE_COLOR_WHITE },
		{ .position = { .x = 0.0f, .y = 0.0f }, .texcoords = { .x = 0.0f, .y = 0.0f }, .color = ROSE_COLOR_WHITE },
		{ .position = { .x = 1.0f, .y = 1.0f }, .texcoords = { .x = 1.0f, .y = 1.0f }, .color = ROSE_COLOR_WHITE },
		{ .position = { .x = 0.0f, .y = 1.0f }, .texcoords = { .x = 0.0f, .y = 1.0f }, .color = ROSE_COLOR_WHITE },
	};
	
	rose__quad_buffer = ROSE__VertexBufferCreate((uint32_t)sizeof(quad));
	ROSE__VertexBufferUpload(rose__quad_buffer, quad, (uint32_t)sizeof(quad));
	
	rose__start_ticks = SDL_GetTicksNS();
	rose__fps_ticks = rose__start_ticks;
	
	rose__alive = true;
	rose__open = true;
}

void ROSE_Quit(void)
{
	ROSE_CHECK_ALIVE(true);
	ROSE_CHECK_FRAME(false);
	
	ROSE_ASSERT(rose__texture_count == 0);
	ROSE_ASSERT(rose__shape_count == 0);
	ROSE_ASSERT(rose__sprite_count == 0);
	ROSE_ASSERT(rose__font_count == 0);
	ROSE_ASSERT(rose__text_count == 0);
	ROSE_ASSERT(rose__mesh_count == 0);
	
	SDL_CHECK(SDL_WaitForGPUIdle(rose__device));
	
	if (rose__depth_texture != nullptr) {
		SDL_ReleaseGPUTexture(rose__device, rose__depth_texture);
	}
	
	SDL_ReleaseGPUTransferBuffer(rose__device, rose__upload_buffer);
	SDL_ReleaseGPUBuffer(rose__device, rose__quad_buffer);
	SDL_ReleaseGPUTexture(rose__device, rose__white_texture);
	
	for (unsigned filter = 0; filter < ROSE_FILTER_COUNT; filter++) {
		for (unsigned wrap = 0; wrap < ROSE_WRAP_COUNT; wrap++) {
			SDL_ReleaseGPUSampler(rose__device, rose__samplers[filter][wrap]);
			rose__samplers[filter][wrap] = nullptr;
		}
	}
	
	for (unsigned i = 0; i < ROSE_PRIMITIVE_COUNT; i++) {
		SDL_ReleaseGPUGraphicsPipeline(rose__device, rose__pipelines_2d[i]);
		SDL_ReleaseGPUGraphicsPipeline(rose__device, rose__pipelines_3d[i]);
		rose__pipelines_2d[i] = nullptr;
		rose__pipelines_3d[i] = nullptr;
	}
	
	SDL_ReleaseWindowFromGPUDevice(rose__device, rose__window);
	SDL_DestroyGPUDevice(rose__device);
	SDL_DestroyWindow(rose__window);
	SDL_Quit();
	
	rose__window = nullptr;
	rose__device = nullptr;
	rose__command_buffer = nullptr;
	rose__swapchain_texture = nullptr;
	rose__swapchain_width = 0;
	rose__swapchain_height = 0;
	rose__render_pass = nullptr;
	
	rose__depth_texture = nullptr;
	rose__depth_format = SDL_GPU_TEXTUREFORMAT_INVALID;
	rose__depth_width = 0;
	rose__depth_height = 0;
	
	rose__bound_pipeline = nullptr;
	rose__white_texture = nullptr;
	rose__quad_buffer = nullptr;
	rose__upload_buffer = nullptr;
	rose__minimized = false;
	
	memset(rose__key_pressed, 0, sizeof(rose__key_pressed));
	memset(rose__key_released, 0, sizeof(rose__key_released));
	memset(rose__mouse_pressed, 0, sizeof(rose__mouse_pressed));
	memset(rose__mouse_released, 0, sizeof(rose__mouse_released));
	rose__mouse_scroll = 0.0f;
	rose__mouse_velocity = ROSE_VEC2_ZERO;
	
	rose__start_ticks = 0;
	rose__frame_ticks = 0;
	rose__frame_delta = 0.0f;
	rose__fps_ticks = 0;
	rose__fps_frames = 0;
	rose__fps = 0.0f;
	
	rose__alive = false;
	rose__open = false;
}

bool ROSE_WindowVSync(const bool vsync)
{
	ROSE_CHECK_ALIVE(true);
	ROSE_CHECK_FRAME(false);
	
	SDL_GPUPresentMode mode = SDL_GPU_PRESENTMODE_VSYNC;
	
	if (!vsync) {
		if (SDL_WindowSupportsGPUPresentMode(rose__device, rose__window, SDL_GPU_PRESENTMODE_IMMEDIATE)) {
			mode = SDL_GPU_PRESENTMODE_IMMEDIATE;
		} else if (SDL_WindowSupportsGPUPresentMode(rose__device, rose__window, SDL_GPU_PRESENTMODE_MAILBOX)) {
			mode = SDL_GPU_PRESENTMODE_MAILBOX;
		}
	}
	
	SDL_CHECK(SDL_SetGPUSwapchainParameters(rose__device, rose__window, SDL_GPU_SWAPCHAINCOMPOSITION_SDR, mode));
	
	if (!vsync && (mode == SDL_GPU_PRESENTMODE_VSYNC)) {
		return false;
	}
	
	return true;
}

void ROSE_WindowFullscreen(const bool fullscreen)
{
	ROSE_CHECK_ALIVE(true);
	
	SDL_CHECK(SDL_SetWindowFullscreen(rose__window, fullscreen));
}

void ROSE_WindowResize(unsigned width, unsigned height)
{
	ROSE_CHECK_ALIVE(true);
	
	ROSE_ASSERT(width != 0 && width <= INT_MAX);
	ROSE_ASSERT(height != 0 && height <= INT_MAX);
	
	constexpr unsigned min = ROSE_MIN_SCREEN_SIZE;
	width  = (width  < min) ? (min) : (width);
	height = (height < min) ? (min) : (height);
	
	SDL_CHECK(SDL_SetWindowSize(rose__window, (int)width, (int)height));
}

void ROSE_WindowTitle(const char* title)
{
	ROSE_CHECK_ALIVE(true);
	
	ROSE_ASSERT(title != nullptr);
	
	SDL_CHECK(SDL_SetWindowTitle(rose__window, title));
}

void ROSE_WindowIcon(const ROSE_Image* image)
{
	ROSE_CHECK_ALIVE(true);
	
	ROSE_ASSERT(image != nullptr);
	ROSE_ASSERT(image->pixels != nullptr);
	ROSE_ASSERT(image->width <= INT_MAX / sizeof(uint32_t));
	ROSE_ASSERT(image->height <= INT_MAX);
	
	const int width = (int)image->width;
	const int height = (int)image->height;
	const int pitch = (int)(image->width * sizeof(uint32_t));
	
	SDL_Surface* surface;
	SDL_CHECK(surface = SDL_CreateSurfaceFrom(width, height, SDL_PIXELFORMAT_ABGR8888, image->pixels, pitch));
	SDL_CHECK(SDL_SetWindowIcon(rose__window, surface));
	SDL_DestroySurface(surface);
}

bool ROSE_WindowMinimized(void)
{
	ROSE_CHECK_ALIVE(true);
	
	return rose__minimized;
}

bool ROSE_WindowIsOpen(void)
{
	ROSE_CHECK_ALIVE(true);
	ROSE_CHECK_FRAME(false);
	
	const uint64_t ticks = SDL_GetTicksNS();
	rose__frame_delta = (rose__frame_ticks != 0) ? (float)((double)(ticks - rose__frame_ticks) / (double)SDL_NS_PER_SECOND) : (0.0f);
	rose__frame_ticks = ticks;
	rose__fps_frames++;
	
	if (ticks - rose__fps_ticks >= ROSE_FPS_INTERVAL_NS) {
		rose__fps = (float)((double)rose__fps_frames * (double)SDL_NS_PER_SECOND / (double)(ticks - rose__fps_ticks));
		rose__fps_ticks = ticks;
		rose__fps_frames = 0;
	}
	
	memset(rose__key_pressed, 0, sizeof(rose__key_pressed));
	memset(rose__key_released, 0, sizeof(rose__key_released));
	memset(rose__mouse_pressed, 0, sizeof(rose__mouse_pressed));
	memset(rose__mouse_released, 0, sizeof(rose__mouse_released));
	rose__mouse_scroll = 0.0f;
	rose__mouse_velocity = ROSE_VEC2_ZERO;
	
	SDL_Event event;
	
	while (SDL_PollEvent(&event)) {
		switch (event.type) {
			case (SDL_EVENT_QUIT):
			case (SDL_EVENT_WINDOW_CLOSE_REQUESTED): {
				rose__open = false;
			} break;
			case (SDL_EVENT_KEY_DOWN): {
				if (!event.key.repeat && event.key.scancode < SDL_SCANCODE_COUNT) {
					rose__key_pressed[event.key.scancode] = true;
				}
			} break;
			case (SDL_EVENT_KEY_UP): {
				if (event.key.scancode < SDL_SCANCODE_COUNT) {
					rose__key_released[event.key.scancode] = true;
				}
			} break;
			case (SDL_EVENT_MOUSE_BUTTON_DOWN): {
				if (event.button.button < ROSE_MOUSE_BUTTON_COUNT) {
					rose__mouse_pressed[event.button.button] = true;
				}
			} break;
			case (SDL_EVENT_MOUSE_BUTTON_UP): {
				if (event.button.button < ROSE_MOUSE_BUTTON_COUNT) {
					rose__mouse_released[event.button.button] = true;
				}
			} break;
			case (SDL_EVENT_MOUSE_WHEEL): {
				const float direction = (event.wheel.direction == SDL_MOUSEWHEEL_FLIPPED) ? (-1.0f) : (1.0f);
				rose__mouse_scroll += event.wheel.y * direction;
			} break;
			case (SDL_EVENT_MOUSE_MOTION): {
				rose__mouse_velocity.x += event.motion.xrel;
				rose__mouse_velocity.y += event.motion.yrel;
			} break;
			default: break;
		}
	}
	
	rose__minimized = (SDL_GetWindowFlags(rose__window) & SDL_WINDOW_MINIMIZED) != 0;
	
	return rose__open;
}

float ROSE_WindowFPS(void)
{
	ROSE_CHECK_ALIVE(true);
	
	return rose__fps;
}

float ROSE_FrameDelta(void)
{
	ROSE_CHECK_ALIVE(true);
	
	return rose__frame_delta;
}

double ROSE_Time(void)
{
	ROSE_CHECK_ALIVE(true);
	
	return (double)(SDL_GetTicksNS() - rose__start_ticks) / (double)SDL_NS_PER_SECOND;
}

ROSE_Vec2 ROSE_WindowSize(void)
{
	ROSE_CHECK_ALIVE(true);
	
	return (ROSE_Vec2) {
		.x = (float)rose__swapchain_width,
		.y = (float)rose__swapchain_height,
	};
}

void ROSE_FrameClear(const ROSE_Color color)
{
	ROSE_CHECK_ALIVE(true);
	ROSE_CHECK_FRAME(false);
	
	if (rose__minimized) {
		SDL_Delay(10);
	}
	
	SDL_CHECK(rose__command_buffer = SDL_AcquireGPUCommandBuffer(rose__device));
	SDL_CHECK(SDL_WaitAndAcquireGPUSwapchainTexture(rose__command_buffer, rose__window, &rose__swapchain_texture, &rose__swapchain_width, &rose__swapchain_height));
	
	if (rose__swapchain_texture != nullptr) {
		const bool resized =
			rose__depth_texture == nullptr ||
			(rose__depth_width != rose__swapchain_width) ||
			(rose__depth_height != rose__swapchain_height);
		
		if (resized) {
			if (rose__depth_texture != nullptr) {
				SDL_ReleaseGPUTexture(rose__device, rose__depth_texture);
			}
			
			const SDL_GPUTextureCreateInfo depth_info = {
				.type = SDL_GPU_TEXTURETYPE_2D,
				.format = rose__depth_format,
				.usage = SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET,
				.width = rose__swapchain_width,
				.height = rose__swapchain_height,
				.layer_count_or_depth = 1,
				.num_levels = 1,
			};
			
			SDL_CHECK(rose__depth_texture = SDL_CreateGPUTexture(rose__device, &depth_info));
			rose__depth_width = rose__swapchain_width;
			rose__depth_height = rose__swapchain_height;
		}
		
		const SDL_GPUDepthStencilTargetInfo depth_target = {
			.texture = rose__depth_texture,
			.clear_depth = 1.0f,
			.load_op = SDL_GPU_LOADOP_CLEAR,
			.store_op = SDL_GPU_STOREOP_DONT_CARE,
			.stencil_load_op = SDL_GPU_LOADOP_DONT_CARE,
			.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE,
			.cycle = true,
		};
		
		const SDL_GPUColorTargetInfo target = {
			.texture = rose__swapchain_texture,
			.clear_color = {
				.r = color.r,
				.g = color.g,
				.b = color.b,
				.a = color.a,
			},
			.load_op  = SDL_GPU_LOADOP_CLEAR,
			.store_op = SDL_GPU_STOREOP_STORE,
		};
		
		SDL_CHECK(rose__render_pass = SDL_BeginGPURenderPass(rose__command_buffer, &target, 1, &depth_target));
	}
	
	rose__frame = true;
}

void ROSE_FrameRender(void)
{
	ROSE_CHECK_ALIVE(true);
	ROSE_CHECK_FRAME(true);
	
	if (rose__render_pass != nullptr) {
		SDL_EndGPURenderPass(rose__render_pass);
		rose__render_pass = nullptr;
		rose__bound_pipeline = nullptr;
	}
	
	SDL_CHECK(SDL_SubmitGPUCommandBuffer(rose__command_buffer));
	rose__command_buffer = nullptr;
	rose__swapchain_texture = nullptr;
	
	rose__frame = false;
}

