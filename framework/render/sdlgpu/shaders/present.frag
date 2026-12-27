#version 450
// Part of OpenApoc's SDL_GPU renderer: draws the finished frame (the back buffer) onto the window.
// The window shows colour only, so alpha is written as 1 (the back buffer's alpha is not opaque).
// Sharp bilinear keeps each back buffer pixel whole and blends only across the window pixel where
// two meet; the sampler is then linear. Scanlines are sharp bilinear with the lower half of each
// back buffer row darkened, blended across one window pixel. CRT draws each row as a beam: soft
// from side to side, brightest at the row's middle and wider where the picture is brighter, so
// bright rows glow into the gaps and dark ones show clear lines; the two nearest rows' beams add
// up, in linear light, and the screen's edges are a little darker. Scale2x doubles the frame by the published Scale2x rules (a quarter of a pixel takes a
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

// One row's colour at x, in linear light: a beam that spreads to the neighbouring pixels
vec3 beamRow(int row, float x)
{
	int first = int(floor(x - 0.5)) - 1;
	vec3 sum = vec3(0.0);
	float weights = 0.0;
	for (int i = 0; i < 4; i++)
	{
		float distance = (x - (float(first + i) + 0.5)) / 0.45;
		float weight = exp(-0.5 * distance * distance);
		vec3 colour = pixel(ivec2(first + i, row));
		sum += colour * colour * weight;
		weights += weight;
	}
	return sum / weights;
}

vec3 crt(vec2 texel)
{
	int above = int(floor(texel.y - 0.5));
	vec3 light = vec3(0.0);
	for (int i = 0; i < 2; i++)
	{
		vec3 colour = beamRow(above + i, texel.x);
		float brightness = dot(colour, vec3(0.299, 0.587, 0.114));
		float width = mix(0.24, 0.38, sqrt(brightness));
		float distance = (texel.y - (float(above + i) + 0.5)) / width;
		light += colour * exp(-0.5 * distance * distance);
	}
	vec2 edge = texcoord * (1.0 - texcoord);
	light *= 1.3 * pow(edge.x * edge.y * 16.0, 0.08);
	return sqrt(min(light, vec3(1.0)));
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
		out_colour = vec4(crt(texel), 1.0);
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
