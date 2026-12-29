
/*
 *   Shader [triangles.vert]
 */

#version 450

#ifndef VULKAN
#extension GL_KHR_vulkan_glsl : enable
#endif

layout(location = 0) in vec2 in_position;
layout(location = 1) in vec2 in_texcoords;
layout(location = 2) in vec4 in_color;

layout(location = 0) out vec2 out_texcoords;
layout(location = 1) out vec4 out_color;
layout(location = 2) out vec2 out_detail_texcoords;
layout(location = 3) out float out_detail_strength;

layout(set = 1, binding = 0, std140) uniform Draw {
	mat4 camera;
	float detail_scale;
	float detail_strength;
} draw;

void main()
{
	gl_Position = draw.camera * vec4(in_position, 0.0, 1.0);
	out_texcoords = in_texcoords;
	out_color = in_color;
	out_detail_texcoords = in_position * draw.detail_scale;
	out_detail_strength = draw.detail_strength;
}

