#version 460 core

// Unlit shader: outputs the vertex color as-is (used for lines / debug geometry).
// Attribute locations match Vertex: 0 = position, 1 = normal (unused), 2 = color.
layout(location = 0) in vec3 aPosition;
layout(location = 2) in vec3 aColor;

// object space -> world space -> view (camera) space -> clip space
uniform mat4 uModel;
uniform mat4 uView;
uniform mat4 uProjection;

out vec3 vertexColor;

void main()
{
    gl_Position = uProjection * uView * uModel * vec4(aPosition, 1.0);
    vertexColor = aColor;
}
