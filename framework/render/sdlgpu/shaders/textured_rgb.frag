#version 450
// Part of OpenApoc's SDL_GPU renderer, ported from the GLES 3.0 renderer's shaders (same maths;
// the only change is that y is negated for every target, because SDL GPU targets are top-down).
// Resource sets follow SDL's layout: vertex uniforms in set 1, fragment textures in set 2.
// Compiled by tools/shaders/compile_shaders.sh.

layout(location = 0) in vec2 texcoord;
layout(location = 1) in vec4 tint;
layout(location = 0) out vec4 out_colour;
// Nearest or linear, as the draw asks
layout(set = 2, binding = 0) uniform sampler2D rgb_texture;
void main()
{
	vec2 normalised_texture_coords = texcoord / vec2(textureSize(rgb_texture, 0));
	out_colour = texture(rgb_texture, normalised_texture_coords) * tint;
}
