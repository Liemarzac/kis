#version 450

// Uniforms
layout(set = 0, binding = 0) uniform ObjectUBO
{
    mat4 m_modelViewProj;
    vec4 m_emissive;    // x: intensity.
} objectUBO;

// Vertex input
layout(location = 0) in vec3 inPosition;
layout(location = 1) in vec2 inUV;

// Vertex output
layout(location = 0) out vec2 outUV;
layout(location = 1) flat out float outIntensity;

void main()
{
    outUV = inUV;
    outIntensity = objectUBO.m_emissive.x;
    gl_Position = objectUBO.m_modelViewProj * vec4(inPosition, 1.0);
}
