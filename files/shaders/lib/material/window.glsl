#if @windowGlass && @oblivionLighting && @normalMap && @normalMapSpecular && !@envMap
    #define REFLECT_WINDOW_SKY
    uniform vec3 windowSkyColor;
    uniform mat4 osg_ViewMatrixInverse;

    // The authored normal alpha masks out the lead strips.
    vec3 windowReflection(vec3 viewVec, vec3 viewNormal, float mask)
    {
        vec3 reflected = mat3(osg_ViewMatrixInverse) * reflect(viewVec, viewNormal);
        float skyFraction = mix(0.4, 1.0, smoothstep(-0.3, 0.4, reflected.z));
        return windowSkyColor * mask * (2.6 * skyFraction);
    }
#endif
