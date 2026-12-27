#version 450
// Part of OpenApoc's SDL_GPU renderer: draws the finished frame (the back buffer) onto the window.
// The window shows colour only, so alpha is written as 1 (the back buffer's alpha is not opaque).
// Sharp bilinear keeps each back buffer pixel whole and blends only across the window pixel where
// two meet; the sampler is then linear. Scanlines are sharp bilinear with the lower half of each
// back buffer row darkened, blended across one window pixel. CRT draws each row as a beam that is
// brightest at the row's middle and wider where the picture is brighter, through an aperture
// grille (red, green and blue window pixel columns) when pixels are three or more window pixels
// wide. Scale2x doubles the frame by the published Scale2x rules (a quarter of a pixel takes a
// neighbour's colour where the two neighbours that meet at its corner match and the two across
// from them differ), then shows each quarter as nearest sampling would.
// All of these are OpenApoc's own, not ports of other shaders. Fragment uniforms are in set 3, as
// SDL lays them out.
// Compiled by tools/shaders/compile_shaders.sh.

layout(location = 0) in vec2 texcoord;
layout(location = 0) out vec4 out_colour;
layout(set = 2, binding = 0) uniform sampler2D back_buffer;
layout(set = 3, binding = 0) uniform Present
{
	// x, y: the back buffer's size; z, w: window pixels per back buffer pixel
	vec4 scale;
	// x: 0 to sample as the sampler does, 1 sharp bilinear, 2 scanlines, 3 CRT, 4 Scale2x;
	// y: scanline darkness
	vec4 mode;
};

vec3 pixel(ivec2 at)
{
	return texelFetch(back_buffer, clamp(at, ivec2(0), ivec2(scale.xy) - 1), 0).rgb;
}

vec3 scale2x(vec2 texel)
{
	ivec2 at = ivec2(floor(texel));
	bvec2 high = greaterThanEqual(fract(texel), vec2(0.5));
	vec3 e = pixel(at);
	vec3 b = pixel(at + ivec2(0, -1));
	vec3 d = pixel(at + ivec2(-1, 0));
	vec3 f = pixel(at + ivec2(1, 0));
	vec3 h = pixel(at + ivec2(0, 1));
	// The two neighbours that meet at this quarter's corner, and the two across from them
	vec3 side = high.x ? f : d;
	vec3 other = high.x ? d : f;
	vec3 vertical = high.y ? h : b;
	vec3 across = high.y ? b : h;
	if (side == vertical && side != other && vertical != across)
	{
		return side;
	}
	return e;
}

void main()
{
	vec2 texel = texcoord * scale.xy;
	if (mode.x > 3.5)
	{
		out_colour = vec4(scale2x(texel), 1.0);
		return;
	}
	vec2 uv = texcoord;
	if (mode.x > 0.5)
	{
		vec2 centreDistance = fract(texel) - 0.5;
		vec2 range = max(vec2(0.0), 0.5 - 0.5 / scale.zw);
		vec2 f = (centreDistance - clamp(centreDistance, -range, range)) * scale.zw + 0.5;
		uv = (floor(texel) + f) / scale.xy;
	}
	if (mode.x > 2.5)
	{
		// The row's colour, at its middle
		uv.y = (floor(texel.y) + 0.5) / scale.y;
		vec3 colour = texture(back_buffer, uv).rgb;
		float brightness = dot(colour, vec3(0.299, 0.587, 0.114));
		float width = mix(0.28, 0.42, brightness);
		float distance = (fract(texel.y) - 0.5) / width;
		colour *= 1.4 * exp(-0.5 * distance * distance);
		if (scale.z >= 3.0)
		{
			int column = int(gl_FragCoord.x) % 3;
			vec3 grille = vec3(0.8);
			grille[column] = 1.2;
			colour *= grille;
		}
		out_colour = vec4(min(colour, vec3(1.0)), 1.0);
		return;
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
