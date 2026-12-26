#version 450
// Part of OpenApoc's SDL_GPU renderer, ported from the GLES 3.0 renderer's shaders (same maths;
// the only change is that y is negated for every target, because SDL GPU targets are top-down).
// Resource sets follow SDL's layout: vertex uniforms in set 1, fragment textures in set 2.
// Compiled by tools/shaders/compile_shaders.sh.

layout(location = 0) in vec4 colour;
layout(location = 0) out vec4 out_colour;
void main()
{
	out_colour = colour;
}
