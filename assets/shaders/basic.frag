#version 460 core

in vec3 vertexColor;

// multiplies the vertex color (lets one mesh be drawn in different colors)
uniform vec3 uTint;

out vec4 FragColor;

void main()
{
    FragColor = vec4(vertexColor * uTint, 1.0);
}
