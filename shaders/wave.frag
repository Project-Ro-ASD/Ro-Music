#version 440

layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;

layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    float progress;
    float amplitude;
    float phase;
    float hoverAmount;
    vec4 activeColor;
    vec4 inactiveColor;
};

void main()
{
    float x = qt_TexCoord0.x;
    float y = qt_TexCoord0.y;
    float played = 1.0 - step(progress, x);
    float energy = mix(amplitude, amplitude * 0.22, hoverAmount);
    float envelope = smoothstep(0.0, 0.08, x)
        * (1.0 - smoothstep(max(0.0, progress - 0.10), max(0.001, progress), x));
    float primary = sin(x * 34.0 + phase);
    float secondary = sin(x * 73.0 - phase * 0.71) * 0.28;
    float waveY = 0.5 + (primary + secondary) * (0.055 + energy * 0.16) * envelope * played;
    float flatY = 0.5;
    float targetY = mix(flatY, waveY, played);
    float thickness = mix(0.022, 0.032, hoverAmount);
    float line = 1.0 - smoothstep(thickness, thickness + 0.018, abs(y - targetY));
    vec4 color = mix(inactiveColor, activeColor, played);
    fragColor = color * line * qt_Opacity;
}
