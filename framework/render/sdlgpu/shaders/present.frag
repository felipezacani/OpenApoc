#version 450
// Part of OpenApoc's SDL_GPU renderer: draws the finished frame (the back buffer) onto the window.
// The window shows colour only, so alpha is written as 1 (the back buffer's alpha is not opaque).
// Compiled by tools/shaders/compile_shaders.sh.

layout(location = 0) in vec2 texcoord;
layout(location = 0) out vec4 out_colour;
layout(set = 2, binding = 0) uniform sampler2D back_buffer;
void main()
{
	out_colour = vec4(texture(back_buffer, texcoord).rgb, 1.0);
}
