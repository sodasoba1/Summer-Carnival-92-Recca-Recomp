#version 460

/*
 * cyc_deko3d picture quad -- vertex stage.
 *
 * Draws one quad without a vertex buffer: the six vertices of two triangles
 * come from gl_VertexID, and the destination rectangle arrives in a uniform
 * block (see cyc_deko3d.c). Compiled by uam at build time.
 */

const vec2 corners[6] = vec2[6](
    vec2(0.0, 0.0), vec2(1.0, 0.0), vec2(0.0, 1.0),
    vec2(0.0, 1.0), vec2(1.0, 0.0), vec2(1.0, 1.0)
);

layout (std140, binding = 0) uniform Picture
{
    vec4 rect; /* x0, y0, x1, y1 in normalized device coordinates */
} u;

layout (location = 0) out vec2 vTexCoord;

void main()
{
    vec2 corner = corners[gl_VertexID];
    vTexCoord = corner;
    gl_Position = vec4(mix(u.rect.xy, u.rect.zw, corner), 0.5, 1.0);
}
