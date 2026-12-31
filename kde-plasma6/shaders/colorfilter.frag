#version 140
// SPDX-License-Identifier: GPL-2.0-or-later
#include "saturation.glsl"
#include "colormanagement.glsl"

uniform sampler2D sampler;
uniform vec4 modulation;
uniform mat3 colorMatrix;
uniform float applyInSrgb;

in vec2 texcoord0;
out vec4 fragColor;

vec3 linearToSrgb(vec3 c)
{
    vec3 clamped = max(c, vec3(0.0));
    vec3 lo = clamped * 12.92;
    vec3 hi = 1.055 * pow(max(clamped, vec3(1e-7)), vec3(1.0 / 2.4)) - 0.055;
    return mix(lo, hi, step(vec3(0.0031308), clamped));
}

vec3 srgbToLinear(vec3 c)
{
    vec3 clamped = max(c, vec3(0.0));
    vec3 lo = clamped / 12.92;
    vec3 hi = pow((clamped + 0.055) / 1.055, vec3(2.4));
    return mix(lo, hi, step(vec3(0.04045), clamped));
}

void main()
{
    vec4 tex = texture2D(sampler, texcoord0);
    tex = sourceEncodingToNitsInDestinationColorspace(tex);
    tex = adjustSaturation(tex);

    if (applyInSrgb > 0.5) {
        // Match G-dH/gnome-colorblind-filters (gamma-encoded sRGB math + [0, 1] clamp).
        float refNits = max(destinationReferenceLuminance, 1.0);
        vec3 srgb = linearToSrgb(tex.rgb / refNits);
        vec3 filtered = clamp(colorMatrix * srgb, vec3(0.0), vec3(1.0));
        tex.rgb = srgbToLinear(filtered) * refNits;
    } else {
        // Pure linear 3x3 transform is scale-invariant and preserves HDR luminance ratios.
        tex.rgb = max(colorMatrix * tex.rgb, vec3(0.0));
    }

    tex *= modulation;
    fragColor = nitsToDestinationEncoding(tex);
}
