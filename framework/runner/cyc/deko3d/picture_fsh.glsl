#version 460

/*
 * cyc_deko3d picture quad -- fragment stage.
 *
 * Samples the engine's picture texture. The engine's buffer is ARGB8888, so
 * its bytes in memory are B, G, R, A; sampled as RGBA8_Unorm the red and
 * blue channels swap back here.
 */

layout (location = 0) in vec2 vTexCoord;
layout (location = 0) out vec4 outColor;

layout (binding = 0) uniform sampler2D picture;

void main()
{
    vec4 texel = texture(picture, vTexCoord);
    outColor = texel.bgra;
}
