// Transform only the resolved world. HUD and menu layers are drawn later.
uniform vec3 menuTint;
uniform vec3 visionTint;

vec4 applyMenuTint(vec4 scene)
{
    if (visionTint != vec3(0.0))
    {
        // Preserve bright detail until after the stock DP3 and MUL.
        float intensity = dot(scene.rgb, vec3(1.0));
        scene.rgb = clamp(intensity * visionTint, 0.0, 1.0);
    }
    if (menuTint == vec3(0.0))
        return scene;
    float luminance = dot(scene.rgb, vec3(0.299, 0.587, 0.114));
    return vec4(luminance + menuTint, scene.a);
}
