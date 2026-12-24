#version 450

// Pixel input
layout(location = 0) in vec3 inColor;
layout(location = 1) in vec3 inNormal;

// Pixel output
layout(location = 0) out vec4 outColor;

void main()
{
    // Unlit color, with a little shading from a fixed direction so the arrows read as 3D.
    const vec3 lightDir = normalize(vec3(0.4, 0.6, 1.0));
    const float shade = 0.6 + 0.4 * max(dot(normalize(inNormal), lightDir), 0.0);
    outColor = vec4(inColor * shade, 1.0);
}
