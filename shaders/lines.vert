
/*
 *   Shader [lines.vert]
 */

#version 450

#ifndef VULKAN
#extension GL_KHR_vulkan_glsl : enable
#endif

struct Style {
	float color[4];
	float width;
};

layout(location = 0) in vec2 in_from;
layout(location = 1) in vec2 in_to;
layout(location = 2) in uint in_style;

layout(location = 0) out vec2 out_position;
layout(location = 1) flat out float out_length;
layout(location = 2) flat out float out_radius;
layout(location = 3) flat out vec4 out_color;

layout(set = 0, binding = 0, std430) readonly buffer Styles {
	Style styles[];
};

layout(set = 1, binding = 0, std140) uniform Draw {
	mat4 camera;
	vec2 window;
} draw;

vec2 to_pixels(vec2 position)
{
	vec4 point = draw.camera * vec4(position, 0.0, 1.0);
	return point.xy / point.w * draw.window * 0.5;
}

void main()
{
	Style style = styles[in_style];
	vec2 from = to_pixels(in_from);
	vec2 to = to_pixels(in_to);
	float line_length = distance(from, to);
	float radius = style.width * 0.5;
	float reach = radius + 0.5;
	vec2 along = (to - from) / max(line_length, 0.0001);
	vec2 across = vec2(-along.y, along.x);
	out_position.x = ((gl_VertexIndex & 1) == 0) ? -reach : line_length + reach;
	out_position.y = ((gl_VertexIndex & 2) == 0) ? -reach : reach;
	out_length = line_length;
	out_radius = radius;
	out_color = vec4(style.color[0], style.color[1], style.color[2], style.color[3]);
	gl_Position = vec4((from + along * out_position.x + across * out_position.y) / (draw.window * 0.5), 0.0, 1.0);
}

