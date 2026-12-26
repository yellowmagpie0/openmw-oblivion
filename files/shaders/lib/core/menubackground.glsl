// Transform only the resolved world. HUD and menu layers are drawn later.
uniform vec3 menuTint;

vec4 applyMenuTint(vec4 scene)
{
    if (menuTint == vec3(0.0))
        return scene;
    float luminance = dot(scene.rgb, vec3(0.299, 0.587, 0.114));
    return vec4(luminance + menuTint, scene.a);
}
