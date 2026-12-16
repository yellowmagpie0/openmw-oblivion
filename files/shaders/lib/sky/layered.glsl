uniform vec4 lowerSkyColor;
uniform vec4 horizonColor;
varying float skyElevation;

void paintAtmosphere(inout vec4 color)
{
    vec3 lower = mix(horizonColor.rgb, lowerSkyColor.rgb, smoothstep(0.0, 0.20, skyElevation));
    color = vec4(mix(lower, gl_FrontMaterial.emission.rgb, smoothstep(0.15, 0.85, skyElevation)), 1.0);
}

void paintAtmosphereNight(inout vec4 color)
{
    color = texture2D(diffuseMap, diffuseMapUV);
    color.a *= passColor.a * opacity;
    color.a *= smoothstep(0.0, 0.12, skyElevation);
}

void paintClouds(inout vec4 color)
{
    color = texture2D(diffuseMap, diffuseMapUV);
    color.a *= opacity * smoothstep(0.0, 0.12, skyElevation);
    color.xyz = clamp(color.xyz * gl_FrontMaterial.emission.xyz, 0.0, 1.0);
}
