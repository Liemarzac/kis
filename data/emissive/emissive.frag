#version 450

layout(set = 0, binding = 1) uniform sampler2D samplerColor;

// Pixel input
layout(location = 0) in vec2 inUV;
layout(location = 1) flat in float inIntensity;

// Pixel output
layout(location = 0) out vec4 outColor;

void main()
{
    // Unlit: the texture scaled by the intensity. Above 1 the color saturates towards white, like a
    // light source overexposing the camera.
    vec3 color = texture(samplerColor, inUV).rgb * inIntensity;
    const float excess = max(max(color.r, max(color.g, color.b)) - 1.0, 0.0);
    outColor = vec4(min(color + vec3(excess), vec3(1.0)), 1.0);
}
