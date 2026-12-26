#version 450
// Part of OpenApoc's SDL_GPU renderer: draws the finished frame (the back buffer) onto the window.
// The window shows colour only, so alpha is written as 1 (the back buffer's alpha is not opaque).
// Sharp bilinear keeps each back buffer pixel whole and blends only across the window pixel where
// two meet; the sampler is then linear. Scanlines are sharp bilinear with the lower half of each
// back buffer row darkened, blended across one window pixel (OpenApoc's own, not a port of another
// shader). Fragment uniforms are in set 3, as SDL lays them out.
// Compiled by tools/shaders/compile_shaders.sh.

layout(location = 0) in vec2 texcoord;
layout(location = 0) out vec4 out_colour;
layout(set = 2, binding = 0) uniform sampler2D back_buffer;
layout(set = 3, binding = 0) uniform Present
{
	// x, y: the back buffer's size; z, w: window pixels per back buffer pixel
	vec4 scale;
	// x: 0 to sample as the sampler does, 1 sharp bilinear, 2 scanlines; y: scanline darkness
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
	vec3 colour = texture(back_buffer, uv).rgb;
	if (mode.x > 1.5)
	{
		float row = fract(texcoord.y * scale.y);
		float edge = 0.5 / max(scale.w, 1.0);
		colour *= 1.0 - mode.y * smoothstep(0.5 - edge, 0.5 + edge, row);
	}
	out_colour = vec4(colour, 1.0);
}
