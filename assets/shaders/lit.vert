#version 460 core

layout(location = 0) in vec3 aPosition;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec3 aColor;
layout(location = 3) in vec2 aUV;

uniform mat4 uModel;
uniform mat4 uView;
uniform mat4 uProjection;

// transpose(inverse(mat3(uModel))), computed once per object on the CPU.
// Transforms normals correctly even under non-uniform scale.
uniform mat3 uNormalMatrix;

// lighting is done in world space
out vec3 vWorldPosition;
out vec3 vWorldNormal;
out vec3 vColor;
out vec2 vUV;

void main()
{
    vec4 worldPosition = uModel * vec4(aPosition, 1.0);

    vWorldPosition = worldPosition.xyz;
    vWorldNormal = uNormalMatrix * aNormal;
    vColor = aColor;
    vUV = aUV;

    gl_Position = uProjection * uView * worldPosition;
}
