
/*
 *   Shader [letters.vert]
 */

#version 450

#ifndef VULKAN
#extension GL_KHR_vulkan_glsl : enable
#endif

layout(location = 0) in vec2 in_position;
layout(location = 1) in vec2 in_texcoords;

layout(location = 0) out vec2 out_texcoords;
layout(location = 1) flat out vec4 out_color;
layout(location = 2) flat out float out_edge;

layout(set = 1, binding = 0, std140) uniform Draw {
	mat4 camera;
	vec4 color;
	float edge;
} draw;

void main()
{
	gl_Position = draw.camera * vec4(in_position, 0.0, 1.0);
	out_texcoords = in_texcoords;
	out_color = draw.color;
	out_edge = draw.edge;
}

