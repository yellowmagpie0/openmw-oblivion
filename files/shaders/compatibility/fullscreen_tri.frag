#version 120

varying vec2 uv;

#include "lib/core/fragment.h.glsl"
#include "lib/core/menubackground.glsl"

void main()
{
    gl_FragColor = applyMenuTint(samplerLastShader(uv));
}
