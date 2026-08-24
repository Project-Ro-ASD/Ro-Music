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
    float compactness;
    vec4 activeColor;
    vec4 secondaryColor;
    vec4 inactiveColor;
};

float softBell(float value, float center, float width)
{
    float distance = (value - center) / max(width, 0.001);
    return exp(-distance * distance);
}

float silhouetteA(float position)
{
    return 0.035
        + softBell(position, 0.18, 0.14) * 0.31
        + softBell(position, 0.49, 0.18) * 0.62
        + softBell(position, 0.82, 0.12) * 0.25;
}

float silhouetteB(float position)
{
    return 0.035
        + softBell(position, 0.12, 0.10) * 0.14
        + softBell(position, 0.34, 0.16) * 0.46
        + softBell(position, 0.68, 0.19) * 0.39
        + softBell(position, 0.91, 0.08) * 0.13;
}

float silhouetteC(float position)
{
    return 0.035
        + softBell(position, 0.22, 0.18) * 0.42
        + softBell(position, 0.55, 0.12) * 0.19
        + softBell(position, 0.78, 0.17) * 0.54;
}

float silhouetteD(float position)
{
    return 0.035
        + softBell(position, 0.16, 0.12) * 0.20
        + softBell(position, 0.44, 0.21) * 0.53
        + softBell(position, 0.73, 0.11) * 0.18
        + softBell(position, 0.89, 0.08) * 0.12;
}

float morphedSilhouette(float position, float animationPhase)
{
    float cycle = mod(animationPhase * 0.32, 4.0);
    float transition = smoothstep(0.0, 1.0, fract(cycle));

    if (cycle < 1.0)
        return mix(silhouetteA(position), silhouetteB(position), transition);
    if (cycle < 2.0)
        return mix(silhouetteB(position), silhouetteC(position), transition);
    if (cycle < 3.0)
        return mix(silhouetteC(position), silhouetteD(position), transition);
    return mix(silhouetteD(position), silhouetteA(position), transition);
}

void main()
{
    float x = qt_TexCoord0.x;
    float y = qt_TexCoord0.y;
    float played = 1.0 - step(progress, x);
    float energy = clamp(amplitude + hoverAmount * 0.10, 0.0, 1.0);
    float surfacePosition = clamp(x / max(progress, 0.001), 0.0, 1.0);
    float edgeWindow = smoothstep(0.0, 0.035, surfacePosition)
        * (1.0 - smoothstep(0.94, 1.0, surfacePosition));
    float organicProfile = clamp(
        morphedSilhouette(surfacePosition, phase),
        0.0,
        1.0);

    float baselineY = 0.50;
    float heightScale = mix(1.0, 0.46, compactness);
    float maximumHeight = (0.225 + energy * 0.025) * heightScale;
    float shapeHeight = organicProfile * edgeWindow * maximumHeight;
    float contourY = baselineY - shapeHeight;
    float antialias = mix(0.010, 0.016, compactness);
    float lineThickness = mix(0.014, 0.020, hoverAmount);

    float aboveContour = smoothstep(contourY - antialias, contourY + antialias, y);
    float belowBaseline = 1.0 - smoothstep(baselineY - antialias, baselineY + antialias, y);
    float filledShape = aboveContour * belowBaseline * played;
    float fillDepth = clamp((baselineY - y) / max(shapeHeight, 0.001), 0.0, 1.0);

    float baselineDistance = abs(y - baselineY);
    float baselineLine = 1.0 - smoothstep(
        lineThickness,
        lineThickness + antialias,
        baselineDistance);
    float contourDistance = abs(y - contourY);
    float contourHighlight = played * edgeWindow
        * (1.0 - smoothstep(lineThickness * 0.72,
                            lineThickness * 0.72 + antialias,
                            contourDistance));

    float colorFlow = smoothstep(0.04, 0.96, surfacePosition);
    float secondaryMix = clamp(
        0.12 + colorFlow * 0.42
            + softBell(surfacePosition, 0.62, 0.28) * 0.10,
        0.0,
        0.64);
    vec4 artworkBlend = mix(activeColor, secondaryColor, secondaryMix);
    vec4 highlightColor = mix(artworkBlend, vec4(1.0), 0.12);
    float fillAlpha = filledShape * mix(0.92, 0.76, fillDepth);
    float highlightAlpha = contourHighlight * 0.22;

    vec4 baselineColor = mix(inactiveColor, activeColor, played);
    vec3 rgb = artworkBlend.rgb * fillAlpha;
    float alpha = fillAlpha;
    rgb = highlightColor.rgb * highlightAlpha + rgb * (1.0 - highlightAlpha);
    alpha = highlightAlpha + alpha * (1.0 - highlightAlpha);
    rgb = baselineColor.rgb * baselineLine + rgb * (1.0 - baselineLine);
    alpha = baselineLine + alpha * (1.0 - baselineLine);

    fragColor = vec4(rgb, alpha) * qt_Opacity;
}
