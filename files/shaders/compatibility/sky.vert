#version 120

#include "lib/core/vertex.h.glsl"

#include "lib/sky/passes.glsl"

uniform int pass;

varying vec4 passColor;
varying vec2 diffuseMapUV;

#if @layeredSky
uniform mat4 osg_ViewMatrixInverse;
varying float skyElevation;
#endif

void main()
{
    gl_Position = modelToClip(gl_Vertex);
    passColor = gl_Color;
#if @layeredSky
    skyElevation = normalize(mat3(osg_ViewMatrixInverse) * modelToView(gl_Vertex).xyz).z;
#endif

    if (pass == PASS_CLOUDS)
        diffuseMapUV = (gl_TextureMatrix[0] * gl_MultiTexCoord0).xy;
    else
        diffuseMapUV = gl_MultiTexCoord0.xy;
}
