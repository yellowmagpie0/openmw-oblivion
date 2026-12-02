#version 120

#include "lib/core/vertex.h.glsl"

varying vec3 viewPosition;
varying vec3 viewNormal;
varying vec4 viewTangent;
varying vec2 materialUV;

void main()
{
    vec4 view = modelToView(gl_Vertex);
    gl_Position = modelToClip(gl_Vertex);
    gl_ClipVertex = view;
    viewPosition = view.xyz;
    viewNormal = gl_NormalMatrix * gl_Normal;
    viewTangent = vec4(gl_NormalMatrix * gl_MultiTexCoord7.xyz, gl_MultiTexCoord7.w);
    materialUV = gl_MultiTexCoord0.xy;
}
