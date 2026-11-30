#version 460 core

in vec3 vWorldPosition;
in vec3 vWorldNormal;
in vec3 vColor;

out vec4 FragColor;

struct DirectionalLight
{
    vec3 direction; // direction the light travels, normalized
    vec3 color;
    float intensity;
};

uniform DirectionalLight uLight;

uniform vec3 uSkyColor;
uniform vec3 uGroundColor;

uniform vec3 uCameraPosition;

// material
uniform vec3 uBaseColor;         // linear RGB, multiplied with the vertex color
uniform float uShininess;        // specular exponent: higher = smaller, sharper highlight
uniform float uSpecularStrength; // 0 = matte

void main()
{
    // Interpolation across the triangle shortens the normal, so re-normalize per pixel.
    vec3 N = normalize(vWorldNormal);

    // Back faces of open meshes (visible when culling is off) face away from
    // the viewer; flip their normal so they are lit like the front.
    if (!gl_FrontFacing)
    {
        N = -N;
    }

    vec3 L = normalize(-uLight.direction);              // toward the light
    vec3 V = normalize(uCameraPosition - vWorldPosition); // toward the camera
    vec3 H = normalize(L + V);                            // Blinn-Phong half vector

    vec3 radiance = uLight.color * uLight.intensity;

    // Diffuse (Lambert): brightness = cosine of the angle between normal and light
    float NdotL = max(dot(N, L), 0.0);

    // Specular (Blinn-Phong): highlight where the half vector lines up with the normal.
    // No highlight on surfaces facing away from the light.
    float specular = NdotL > 0.0 ? pow(max(dot(N, H), 0.0), uShininess) : 0.0;

    // Hemisphere ambient: blend ground -> sky by how much the normal points up
    vec3 ambient = mix(uGroundColor, uSkyColor, N.y * 0.5 + 0.5);

    vec3 albedo = uBaseColor * vColor;

    vec3 color = albedo * (ambient + NdotL * radiance)
               + uSpecularStrength * specular * radiance;

    // Output is linear; GL_FRAMEBUFFER_SRGB converts it to sRGB for the display.
    FragColor = vec4(color, 1.0);
}
