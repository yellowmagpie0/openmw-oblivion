#version 120

uniform sampler2D diffuseMap;

varying vec2 diffuseMapUV;
varying vec4 passColor;

void main()
{
    // Circle01 in the persuasion model maps a disc of radius 0.268
    // around the middle of the glass texture. The area outside the
    // wheel on the source image is opaque.
    vec2 p = diffuseMapUV - vec2(0.5);
    if (dot(p, p) > 0.25)
        discard;
    gl_FragColor = texture2D(diffuseMap, vec2(0.5) + p * 0.536) * passColor;
}
