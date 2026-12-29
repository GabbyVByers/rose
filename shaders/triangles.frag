
/*
 *   Shader [triangles.frag]
 */

#version 450

#ifndef VULKAN
#extension GL_KHR_vulkan_glsl : enable
#endif

layout(location = 0) in vec2 in_texcoords;
layout(location = 1) in vec4 in_color;
layout(location = 2) in vec2 in_detail_texcoords;
layout(location = 3) in float in_detail_strength;

layout(location = 0) out vec4 out_color;

layout(set = 2, binding = 0) uniform sampler2D image;
layout(set = 2, binding = 1) uniform sampler2D detail;

void main()
{
	float light = 1.0 + (texture(detail, in_detail_texcoords).r - 0.5) * in_detail_strength;
	out_color = texture(image, in_texcoords) * vec4(in_color.rgb * in_color.a * light, in_color.a);
}

