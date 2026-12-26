#version 450
// Part of OpenApoc's SDL_GPU renderer, ported from the GLES 3.0 renderer's shaders (same maths;
// the only change is that y is negated for every target, because SDL GPU targets are top-down).
// Resource sets follow SDL's layout: vertex uniforms in set 1, fragment textures in set 2.
// Compiled by tools/shaders/compile_shaders.sh.

// Four corners in surface coordinates, as a triangle strip: a filled rectangle or a line
layout(location = 0) out vec4 colour;
layout(set = 1, binding = 0) uniform Shape
{
	vec4 positions[4]; // xy
	vec4 colours[4];
	vec2 viewport_size;
};
void main()
{
	colour = colours[gl_VertexIndex];
	vec2 tmpPos = positions[gl_VertexIndex].xy;
	tmpPos /= viewport_size;
	tmpPos -= vec2(0.5, 0.5);
	tmpPos *= vec2(2, 2);
	gl_Position = vec4(tmpPos.x, -tmpPos.y, 0, 1);
}
