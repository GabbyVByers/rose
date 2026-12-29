
/*
 *   Shader [lines.frag]
 */

#version 450

#ifndef VULKAN
#extension GL_KHR_vulkan_glsl : enable
#endif

layout(location = 0) in vec2 in_position;
layout(location = 1) flat in float in_length;
layout(location = 2) flat in float in_radius;
layout(location = 3) flat in vec4 in_color;

layout(location = 0) out vec4 out_color;

void main()
{
	float past_end = max(max(-in_position.x, in_position.x - in_length), 0.0);
	float away = length(vec2(past_end, in_position.y));
	float coverage = clamp(min(away + 0.5, in_radius) - max(away - 0.5, -in_radius), 0.0, 1.0);
	float alpha = in_color.a * coverage;
	out_color = vec4(in_color.rgb * alpha, alpha);
}

