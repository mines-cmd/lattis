#version 440

layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;

layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    vec2 size;
    float radius;
    float amount;
};

void main()
{
    vec2 half_size = size * 0.5;
    vec2 q = abs(qt_TexCoord0 * size - half_size) - half_size + radius;
    float dist = length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - radius;
    float inside = clamp(0.5 - dist, 0.0, 1.0);

    // Keyed to the pixel, so the grain holds still while what is behind it moves.
    float noise = fract(sin(dot(floor(gl_FragCoord.xy), vec2(12.9898, 78.233))) * 43758.5453) * 2.0 - 1.0;
    float alpha = abs(noise) * amount * inside;
    fragColor = vec4(vec3(step(0.0, noise)) * alpha, alpha) * qt_Opacity;
}
