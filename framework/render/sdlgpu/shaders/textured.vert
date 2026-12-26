#version 450
// Part of OpenApoc's SDL_GPU renderer, ported from the GLES 3.0 renderer's shaders (same maths;
// the only change is that y is negated for every target, because SDL GPU targets are top-down).
// Resource sets follow SDL's layout: vertex uniforms in set 1, fragment textures in set 2.
// Compiled by tools/shaders/compile_shaders.sh.

// One quad, its corners already in normalised device coordinates (rotation done on the CPU)
layout(location = 0) out vec2 texcoord;
layout(location = 1) out vec4 tint;
layout(set = 1, binding = 0) uniform Quad
{
	vec4 position_texcoord[4]; // xy: position, zw: texture coordinate from 0 to 1
	vec4 quad_tint;
	vec2 tex_size;
};
void main()
{
	vec4 v = position_texcoord[gl_VertexIndex];
	texcoord = v.zw * tex_size;
	tint = quad_tint;
	gl_Position = vec4(v.x, -v.y, 0, 1);
}
