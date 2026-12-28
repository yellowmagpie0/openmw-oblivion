#version 120

uniform sampler2D diffuseMap;
uniform sampler2D exploration;
uniform bool useExploration;
uniform sampler2D depthMap;
uniform float depthToTexels;
uniform vec2 texel;
uniform vec3 ink;

varying vec2 diffuseMapUV;
varying vec4 passColor;

float shade(vec2 uv)
{
    vec3 color = texture2D(diffuseMap, uv).rgb;
    return dot(color, vec3(0.299, 0.587, 0.114));
}

void main()
{
    vec2 uv = diffuseMapUV;
    // OpenMW's camera renders the terrain bottom-up, while exploration
    // is a top-down image with opaque alpha in undiscovered areas.
    float coverage = useExploration ? 1.0 - texture2D(exploration, vec2(uv.x, 1.0 - uv.y)).a : 1.0;
    float light = shade(uv);
    vec2 dx = vec2(texel.x, 0.0);
    vec2 dy = vec2(0.0, texel.y);
    float edge = length(vec2(shade(uv + dx) - shade(uv - dx), shade(uv + dy) - shade(uv - dy)));
    if (depthToTexels > 0.0)
    {
        // Trace steep changes in the visible surface. Depth differences have
        // the same magnitude with either direction of the depth buffer.
        float dzdx = texture2D(depthMap, uv + dx).r - texture2D(depthMap, uv - dx).r;
        float dzdy = texture2D(depthMap, uv + dy).r - texture2D(depthMap, uv - dy).r;
        float slope = length(vec2(dzdx, dzdy)) * 0.5 * depthToTexels;
        float line = smoothstep(0.8, 2.5, slope) * 0.57 + smoothstep(0.1, 0.38, edge) * 0.12;
        vec3 wash = texture2D(diffuseMap, uv).rgb;
        float alpha = line + 0.27 * (1.0 - line);
        gl_FragData[0] = vec4(mix(wash, ink, line / alpha), smoothstep(0.06, 0.95, coverage) * alpha) * passColor;
        return;
    }

    // Leave the clear pixels transparent. Outline the room edges more
    // strongly than the shaded floor so the XML paper stays visible.
    float floorInk = smoothstep(0.0, 0.08, light) * (0.28 - light * 0.17);
    float lineInk = smoothstep(0.04, 0.27, edge) * 0.72;
    gl_FragData[0] = vec4(ink, coverage * max(lineInk, floorInk)) * passColor;
}
