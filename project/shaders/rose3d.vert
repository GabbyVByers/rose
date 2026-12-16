
/*
 *   Shader [rose3d.vert]
 */

#version 450

#ifndef VULKAN
#extension GL_KHR_vulkan_glsl : enable
#endif

layout(location = 0) in vec3 in_position;
layout(location = 1) in vec2 in_uv;
layout(location = 2) in vec4 in_color;

layout(location = 0) out vec2 out_uv;
layout(location = 1) out vec4 out_color;

layout(set = 1, binding = 0, std140) uniform Draw {
	mat4 mvp;
	vec4 tint;
} draw;

void main()
{
	gl_Position  = draw.mvp * vec4(in_position, 1.0);
	gl_PointSize = 1.0;
	out_uv       = in_uv;
	out_color    = in_color * draw.tint;
}

