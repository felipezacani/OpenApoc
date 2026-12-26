#version 450
// Part of OpenApoc's SDL_GPU renderer: draws the finished frame (the back buffer) onto the window.
// The window shows colour only, so alpha is written as 1 (the back buffer's alpha is not opaque).
// Sharp bilinear keeps each back buffer pixel whole and blends only across the window pixel where
// two meet; the sampler is then linear. Fragment uniforms are in set 3, as SDL lays them out.
// Compiled by tools/shaders/compile_shaders.sh.

layout(location = 0) in vec2 texcoord;
layout(location = 0) out vec4 out_colour;
layout(set = 2, binding = 0) uniform sampler2D back_buffer;
layout(set = 3, binding = 0) uniform Present
{
	// x, y: the back buffer's size; z, w: window pixels per back buffer pixel
	vec4 scale;
	// x: 1 for sharp bilinear, 0 to sample as the sampler does
	vec4 mode;
};
void main()
{
	vec2 uv = texcoord;
	if (mode.x > 0.5)
	{
		vec2 texel = texcoord * scale.xy;
		vec2 centreDistance = fract(texel) - 0.5;
		vec2 range = max(vec2(0.0), 0.5 - 0.5 / scale.zw);
		vec2 f = (centreDistance - clamp(centreDistance, -range, range)) * scale.zw + 0.5;
		uv = (floor(texel) + f) / scale.xy;
	}
	out_colour = vec4(texture(back_buffer, uv).rgb, 1.0);
}
