#version 450
/* soften: the finished picture (binding 2, as large as the target) with each pixel mixed with those round it: three by
   three of them, 1 2 1 both ways, i[0].x pixels apart; f[3].x is how much of that it takes, 0 to 1. A pixel for a pixel, as
   show.frag; it rejects nothing. */
layout(std140, binding = 0) uniform D { vec4 f[8]; ivec4 i[8]; } u;
layout(binding = 2) uniform sampler2D tc0;
layout(location = 0) out vec4 o;
void main()
{
    ivec2 at = ivec2(gl_FragCoord.xy), last = textureSize(tc0, 0) - 1;
    vec3 own = texelFetch(tc0, at, 0).rgb, sum = vec3(0.0);
    for (int y = -1; y <= 1; y++)
        for (int x = -1; x <= 1; x++)
            sum += texelFetch(tc0, clamp(at + ivec2(x, y) * u.i[0].x, ivec2(0), last), 0).rgb * float((2 - abs(x)) * (2 - abs(y)));
    o = vec4(mix(own, sum / 16.0, u.f[3].x), 1.0);
}
