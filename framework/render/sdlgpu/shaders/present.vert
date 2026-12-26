#version 450
// Part of OpenApoc's SDL_GPU renderer: draws the finished frame (the back buffer) onto the window
// with one triangle that covers it. Compiled by tools/shaders/compile_shaders.sh.

layout(location = 0) out vec2 texcoord;
void main()
{
	vec2 uv = vec2(float((gl_VertexIndex << 1) & 2), float(gl_VertexIndex & 2));
	texcoord = vec2(uv.x, 1.0 - uv.y);
	gl_Position = vec4(uv * 2.0 - 1.0, 0, 1);
}
