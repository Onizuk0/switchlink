#version 460
layout(std140, binding = 0) uniform Params {
    vec4 destination; vec4 uvrect; vec4 tint; vec4 viewport;
    vec4 row0; vec4 row1; vec4 row2; vec4 options;
} p;
layout(binding = 0) uniform sampler2D tex0;
layout(binding = 1) uniform sampler2D tex1;
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 color;

float lanczos2(float x) {
    x = abs(x);
    if (x < 0.0001) return 1.0;
    if (x >= 2.0) return 0.0;
    float px = 3.14159265 * x;
    return (sin(px) / px) * (sin(px * 0.5) / (px * 0.5));
}

vec4 yuv_to_dithered_rgb(vec4 yuv) {
    vec3 rgb = vec3(dot(p.row0, yuv), dot(p.row1, yuv), dot(p.row2, yuv));
    float n1 = fract(sin(dot(gl_FragCoord.xy, vec2(12.9898, 78.233))) * 43758.5453);
    float n2 = fract(sin(dot(gl_FragCoord.xy + vec2(1.0), vec2(39.3468, 11.135))) * 43758.5453);
    rgb += (n1 - n2) * (0.75 / 255.0);
    return vec4(clamp(rgb, 0.0, 1.0), 1.0);
}

void main() {
    if (p.options.x < 0.5) {
        color = p.tint; color.rgb *= color.a;
    } else if (p.options.x < 1.5) {
        vec4 s0 = texture(tex0, uv);
        vec4 s1 = (p.options.z > 0.001) ? texture(tex1, uv) : s0;
        color = mix(s0, s1, p.options.z) * p.tint;
        if (p.options.y < 0.5) color.rgb *= color.a; else color.rgb *= p.tint.a;
    } else if (p.options.x < 3.5) {
        vec2 st = p.viewport.zw, uvMax = p.uvrect.zw;
        vec2 luma = clamp(uv, st * 0.5, uvMax - st * 0.5);
        vec2 chroma = clamp(uv + p.options.zw, st, uvMax - st);
        color = yuv_to_dithered_rgb(vec4(texture(tex0, luma).r, texture(tex1, chroma).rg, 1.0));
    } else {
        vec2 st = p.viewport.zw, uvMax = p.uvrect.zw;
        vec2 pos = uv / st - vec2(0.5), base = floor(pos), f = pos - base;
        float wx[4], wy[4], sumx = 0.0, sumy = 0.0;
        for (int i = 0; i < 4; ++i) {
            float d = float(i - 1);
            wx[i] = lanczos2(f.x - d); wy[i] = lanczos2(f.y - d);
            sumx += wx[i]; sumy += wy[i];
        }
        for (int i = 0; i < 4; ++i) { wx[i] /= sumx; wy[i] /= sumy; }
        vec2 minUv = st * 0.5, maxUv = uvMax - st * 0.5;
        float yVal = 0.0;
        for (int iy = 0; iy < 4; ++iy) {
            float rowSum = 0.0;
            float sy = clamp((base.y + float(iy - 1) + 0.5) * st.y, minUv.y, maxUv.y);
            for (int ix = 0; ix < 4; ++ix) {
                float sx = clamp((base.x + float(ix - 1) + 0.5) * st.x, minUv.x, maxUv.x);
                rowSum += texture(tex0, vec2(sx, sy)).r * wx[ix];
            }
            yVal += rowSum * wy[iy];
        }
        if (p.options.x > 4.5) {
            vec2 cUv = clamp(uv, minUv, maxUv);
            float n = texture(tex0, clamp(cUv + vec2(0.0, -st.y), minUv, maxUv)).r;
            float s = texture(tex0, clamp(cUv + vec2(0.0,  st.y), minUv, maxUv)).r;
            float w = texture(tex0, clamp(cUv + vec2(-st.x, 0.0), minUv, maxUv)).r;
            float e = texture(tex0, clamp(cUv + vec2( st.x, 0.0), minUv, maxUv)).r;
            float mn = min(yVal, min(min(n, s), min(w, e)));
            float mx = max(yVal, max(max(n, s), max(w, e)));
            float amp = sqrt(clamp(min(mn, 1.0 - mx) / max(mx, 0.0001), 0.0, 1.0));
            float wCas = -0.185 * amp;
            yVal = clamp((yVal + wCas * (n + s + w + e)) / (1.0 + 4.0 * wCas), mn, mx);
        }
        vec2 chroma = clamp(uv + p.options.zw, st, uvMax - st);
        color = yuv_to_dithered_rgb(vec4(clamp(yVal, 0.0, 1.0), texture(tex1, chroma).rg, 1.0));
    }
}
