#version 450
// Part of OpenApoc's SDL_GPU renderer, ported from the GLES 3.0 renderer's shaders (same maths;
// the only change is that y is negated for every target, because SDL GPU targets are top-down).
// Resource sets follow SDL's layout: vertex uniforms in set 1, fragment textures in set 2.
// Compiled by tools/shaders/compile_shaders.sh.

// One instance per sprite from a sprite sheet page
layout(location = 0) in int in_uses_palette;
layout(location = 1) in int in_page;
layout(location = 2) in vec2 in_spritesheet_position;
layout(location = 3) in vec2 in_spritesheet_size;
layout(location = 4) in vec2 in_screen_position;
layout(location = 5) in vec2 in_screen_size;
layout(location = 6) in vec4 in_tint;
layout(location = 0) out vec2 texcoord;
layout(location = 1) out vec4 tint;
layout(location = 2) flat out int page;
layout(location = 3) flat out int uses_palette;
layout(set = 1, binding = 0) uniform Viewport
{
	vec2 viewport_size;
};
void main()
{
	// The quad's corners in triangle strip order: {0,0}, {0,1}, {1,0}, {1,1}
	vec2 in_position = vec2(float(gl_VertexIndex >> 1), float(gl_VertexIndex & 1));
	uses_palette = in_uses_palette;
	page = in_page;
	tint = in_tint;
	texcoord = in_spritesheet_position + in_position * in_spritesheet_size;
	vec2 tmp_pos = in_screen_position + in_position * in_screen_size;
	tmp_pos = ((tmp_pos / viewport_size) - vec2(0.5, 0.5)) * vec2(2, 2);
	gl_Position = vec4(tmp_pos.x, -tmp_pos.y, 0, 1);
}
