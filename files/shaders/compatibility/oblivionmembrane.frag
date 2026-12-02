#version 120

uniform sampler2D membraneTexture;
uniform sampler2D normalMap;
uniform vec2 textureOffset;
uniform vec4 fillColor;
uniform vec4 edgeColor;
uniform float edgeFalloff;

varying vec3 viewPosition;
varying vec3 viewNormal;
varying vec4 viewTangent;
varying vec2 materialUV;

void main()
{
    vec3 normal = normalize(viewNormal);
    if (dot(viewTangent.xyz, viewTangent.xyz) > 0.00001)
    {
        vec3 tangent = normalize(viewTangent.xyz);
        vec3 bitangent = cross(normal, tangent) * viewTangent.w;
        normal = mat3(tangent, bitangent, normal) * (texture2D(normalMap, materialUV).xyz * 2.0 - 1.0);
    }
    float incidence = clamp(dot(normal, normalize(-viewPosition)), 0.0, 1.0);
    float edge = pow(1.0 - incidence, edgeFalloff);
    vec4 pattern = texture2D(membraneTexture, materialUV + textureOffset);
    float fillAlpha = fillColor.a * pattern.a;
    gl_FragData[0] = vec4((pattern.rgb + fillColor.rgb) * fillAlpha, fillAlpha) + edge * edgeColor;
}
