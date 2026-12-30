#version 450
/* soften: the finished picture (binding 2, as large as the target) with each pixel mixed with those round it: 1 2 1 both ways,
   at a distance of f[3].y of the picture's pixels, whatever the window's size and
   shape, of which the target is f[3].z across and f[3].w down. A distance
   between two of the window's pixels takes from both. f[3].x is how much of that mean it takes, 0 to 1; a distance under one
   window pixel takes less instead. A pixel for a pixel, as show.frag; it rejects nothing. */
layout(std140, binding = 0) uniform D { vec4 f[8]; ivec4 i[8]; } u;
layout(binding = 2) uniform sampler2D tc0;
layout(location = 0) out vec4 o;

/* the weight of the pixel k away, of 4, for a distance of n + part pixels */
float weight(int k, int n, float part)
{
    k = abs(k);
    return k == 0 ? 2.0 : k == n ? 1.0 - part : k == n + 1 ? part : 0.0;
}

void main()
{
    ivec2 at = ivec2(gl_FragCoord.xy), last = textureSize(tc0, 0) - 1;
    vec2 far = u.f[3].y * vec2(last + 1) / u.f[3].zw, away = clamp(far, 1.0, 3.0), part = fract(away);
    float least = min(min(far.x, far.y), 1.0), much = u.f[3].x * least * least;
    ivec2 n = ivec2(away), most = n + ivec2(greaterThan(part, vec2(0.0)));
    vec3 own = texelFetch(tc0, at, 0).rgb, sum = vec3(0.0);
    for (int y = -most.y; y <= most.y; y++)
        for (int x = -most.x; x <= most.x; x++) {
            float w = weight(x, n.x, part.x) * weight(y, n.y, part.y);
            if (w > 0.0)
                sum += texelFetch(tc0, clamp(at + ivec2(x, y), ivec2(0), last), 0).rgb * w;
        }
    o = vec4(mix(own, sum / 16.0, much), 1.0);
}
