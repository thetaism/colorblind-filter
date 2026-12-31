#version 140
// SPDX-License-Identifier: GPL-2.0-or-later
#include "saturation.glsl"
#include "colormanagement.glsl"

uniform sampler2D sampler;
uniform vec4 modulation;
uniform mat3 colorMatrix;

in vec2 texcoord0;
out vec4 fragColor;

void main()
{
    vec4 tex = texture2D(sampler, texcoord0);
    tex = sourceEncodingToNitsInDestinationColorspace(tex);
    tex = adjustSaturation(tex);

    // Pure linear 3x3 transform is scale-invariant, so it preserves HDR luminance ratios.
    vec3 filtered = colorMatrix * tex.rgb;
    tex.rgb = max(filtered, vec3(0.0));
    tex *= modulation;

    fragColor = nitsToDestinationEncoding(tex);
}
