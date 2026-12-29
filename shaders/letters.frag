
/*
 *   Shader [letters.frag]
 */

#version 450

#ifndef VULKAN
#extension GL_KHR_vulkan_glsl : enable
#endif

layout(location = 0) in vec2 in_texcoords;
layout(location = 1) flat in vec4 in_color;
layout(location = 2) flat in float in_edge;

layout(location = 0) out vec4 out_color;

layout(set = 2, binding = 0) uniform sampler2D letters;

void main()
{
	float depth = texture(letters, in_texcoords).a;
	float pixel = length(vec2(dFdx(depth), dFdy(depth)));
	float alpha = in_color.a * smoothstep(in_edge - pixel * 0.5, in_edge + pixel * 0.5, depth);
	out_color = vec4(in_color.rgb * alpha, alpha);
}

