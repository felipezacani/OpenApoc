#version 450
// Part of OpenApoc's SDL_GPU renderer, ported from the GLES 3.0 renderer's shaders (same maths;
// the only change is that y is negated for every target, because SDL GPU targets are top-down).
// Resource sets follow SDL's layout: vertex uniforms in set 1, fragment textures in set 2.
// Compiled by tools/shaders/compile_shaders.sh.

layout(location = 0) in vec2 texcoord;
layout(location = 1) in vec4 tint;
layout(location = 0) out vec4 out_colour;
// R8 unorm (SDL can't sample integer textures): index = round(value * 255)
layout(set = 2, binding = 0) uniform sampler2D palette_texture;
layout(set = 2, binding = 1) uniform sampler2D palette;
void main()
{
	int idx = int(round(texelFetch(palette_texture, ivec2(texcoord.x, texcoord.y), 0).r * 255.0));
	if (idx == 0)
		discard;
	out_colour = texelFetch(palette, ivec2(idx, 0), 0) * tint;
}
