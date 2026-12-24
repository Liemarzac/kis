#version 450

// Uniforms
layout(set = 0, binding = 0) uniform ObjectUBO
{
    mat4 m_modelViewProj;
} objectUBO;

// Vertex input
layout(location = 0) in vec3 inPosition;
layout(location = 2) in vec3 inColor;
layout(location = 3) in vec3 inNormal;

// Vertex output
layout(location = 0) out vec3 outColor;
layout(location = 1) out vec3 outNormal;

void main()
{
    outColor = inColor;
    outNormal = inNormal;
    gl_Position = objectUBO.m_modelViewProj * vec4(inPosition, 1.0);
}
