
/*
 *   Shader [engine.frag]
 */

#version 450

#ifndef VULKAN
#extension GL_KHR_vulkan_glsl : enable
#endif

layout(location = 0) in vec2 in_texcoords;
layout(location = 1) in vec4 in_color;

layout(location = 0) out vec4 out_color;

layout(set = 2, binding = 0) uniform sampler2D image;

void main()
{
	out_color = texture(image, in_texcoords) * vec4(in_color.rgb * in_color.a, in_color.a);
}

