#include "project.hpp"

namespace project {
namespace {
// Every program sees the same light rig and clock. world.xy is the art scale
// and horizon. The last parameter selects a surface or a reflected copy.
constexpr std::string_view shared = R"(
float noiseKey(vec2 cell) {
    vec3 p = fract(vec3(cell.x, cell.y, cell.x) * vec3(0.1031, 0.1030, 0.0973));
    p += dot(p, p.yzx + 33.33);
    return fract((p.x + p.y) * p.z);
}
// Some GLSL drivers already declare noise2 with a vector return type.
float moonwakeNoise(vec2 point) {
    vec2 cell = floor(point);
    vec2 f = fract(point);
    f = f*f*(3.0-2.0*f);
    return mix(mix(noiseKey(cell), noiseKey(cell+vec2(1.0,0.0)), f.x),
               mix(noiseKey(cell+vec2(0.0,1.0)), noiseKey(cell+vec2(1.0)), f.x), f.y);
}
float pool(vec2 d, float radius) {
    vec2 q = d/radius;
    float r = dot(q,q);
    float a = max(0.0, 1.0-r);
    return a*a/(1.0+3.0*r);
}
vec3 radiance(vec2 p, vec4 lamp, vec4 orb, vec4 actors, vec4 aura) {
    vec2 b = p-lamp.xy;
    float spread = 4.0+max(b.x,0.0)*0.107;
    float beam = (1.0-smoothstep(0.25,1.0,abs(b.y-b.x*lamp.z)/spread))
                 *smoothstep(0.0,24.0,b.x)*(1.0-smoothstep(70.0,630.0,b.x));
    vec3 gold = vec3(1.0,0.49,0.115);
    vec3 blue = vec3(0.03,0.95,0.92);
    return gold*lamp.w*(pool(b,157.0)*1.9+beam*1.08)
         + vec3(1.0,0.63,0.17)*orb.z*pool(p-orb.xy,199.0)
         + blue*pool(p-actors.zw,91.0)*0.85
         + aura.rgb*pool(p-actors.xy,168.0)*aura.a*0.9;
}
// The lake and all foreground reflections share a displacement field.
// Its first two channels are displacement, then wave height and crest energy.
vec4 waves(vec2 p, float t, vec4 orb, vec4 wake) {
    vec2 q = floor(p * vec2(0.58,0.8));
    float a = moonwakeNoise(q*vec2(0.042,0.31)+vec2(t*0.63,-t*0.81));
    float b = moonwakeNoise(q*vec2(0.081,0.95)+vec2(-t*0.88,t*0.93));
    float c = sin(0.031*q.x+1.1*q.y+3.8*t+a*8.0);
    vec2 offset = vec2((a-0.5)*25.0+(b-0.5)*14.0+c*2.5, (b-0.5)*9.0+c*1.7);
    vec2 v = (p-wake.xy)*vec2(1.0,2.75);
    float r = length(v);
    float phase = r-orb.w*137.0;
    float envelope = (1.0-smoothstep(0.0,49.0,abs(phase)))*wake.z;
    offset += v/max(1.0,r)*sin(phase*0.31)*envelope*17.0;
    return vec4(offset, a*0.54+b*0.35+c*0.11, envelope*pow(max(0.0,cos(phase*0.31)),5.0));
}
)";

constexpr std::string_view illuminate = R"(
    vec2 p = pos / param[1].x;
    vec4 ink = readPage(uv)*tint;
    if (ink.a == 0.0) return vec4(0.0);
    vec3 lights = radiance(p,param[2],param[3],param[4],param[5]);
    vec3 color = ink.rgb;
    if (param[7].x > 0.5) {
        // A narrow fog bank catches the sweeping beam over the distant ridges.
        color = color*vec3(0.90,0.94,1.0)+lights*0.29;
        color += vec3(0.34,0.21,0.11)*pool(p-param[7].yz,param[7].w);
    } else {
        vec3 base = color*vec3(0.49,0.63,0.84);
        float windows = smoothstep(0.52,0.90,color.r)*smoothstep(0.18,0.38,color.g);
        color = base + lights*(0.07+color*1.28) + vec3(0.93,0.39,0.11)*windows;
    }
    return vec4(color,ink.a);
)";

constexpr std::string_view lake = R"(
    vec4 clockInfo = param[0];
    vec4 world = param[1];
    vec4 lamp = param[2];
    vec4 orb = param[3];
    vec2 p = pos/world.x;
    // Skip wave noise, refraction and lighting under the opaque controls.
    if (p.x > clockInfo.w && p.y > world.w &&
        p.x < param[7].z && p.y < param[7].w) return vec4(0.0);
    if (clockInfo.z < 0.5) {
        vec4 ink = readPage(uv);
        vec3 light = radiance(p,lamp,orb,param[4],param[5]);
        return vec4((ink.rgb + light*0.36*0.42)*tint.rgb,ink.a*tint.a);
    }
    float depth = clamp((p.y-world.y)/(world.z-world.y),0.0,1.0);
    vec4 wave = waves(p,clockInfo.x,orb,param[6]);
    float pull = smoothstep(0.0,0.28,depth);
    vec2 d = wave.xy * pull * vec2(0.00115,0.0014);
    vec4 ink = readPage(vec2(uv.x+d.x, max(0.551,uv.y+d.y)));
    vec3 water = ink.rgb;
    vec2 mirror = vec2(uv.x+d.x*1.3,0.549-depth*0.52+d.y*2.4);
    vec3 sky = readPage(mirror).rgb;
    water = mix(water,sky*vec3(0.55,0.66,0.85),0.25*pull);
    vec2 sampleAt = p+wave.xy*pull;
    float streak = smoothstep(0.64,0.83,wave.z);
    float foam = smoothstep(0.79,0.91,wave.z);
    float moon = max(0.0,1.0-abs(sampleAt.x-param[6].w)/(17.0+depth*146.0));
    vec3 sparkle = mix(vec3(0.07,0.24,0.34),vec3(1.0,0.70,0.40),moon*moon);
    water += sparkle*(0.58*streak+0.57*foam)*pull;
    water += vec3(0.54,0.93,1.0)*wave.w*0.87;
    if (clockInfo.y < 0.5) return vec4(water*tint.rgb,ink.a*tint.a);
    vec3 light = radiance(sampleAt,lamp,orb,param[4],param[5]);
    vec3 lit = water;
    float shine = 0.42+(wave.z*0.4+streak*0.97);
    float path = pool((sampleAt-orb.xy)*vec2(1.9,0.5),98.0);
    lit += (light*0.36+vec3(1.0,0.72,0.3)*path*streak*orb.z)*shine;
    vec2 along = p.yy-param[7].xy;
    vec2 across = abs(sampleAt.xx-vec2(lamp.x,param[4].z));
    vec2 glints = smoothstep(vec2(0.0),vec2(14.0),along)
               * (1.0-smoothstep(vec2(5.0),vec2(246.0,151.0),along))
               * (1.0-smoothstep(vec2(1.0),vec2(43.0,28.0)+max(along,vec2(0.0))*0.21,across));
    lit += (vec3(1.0,0.46,0.07)*glints.x*lamp.w + vec3(0.05,0.81,0.76)*glints.y)
         * (0.18+streak*0.95+foam*0.51);
    return vec4(lit*tint.rgb,ink.a*tint.a);
)";

constexpr std::string_view spirit = R"(
    vec4 clockInfo = param[0];
    vec4 style = param[7];
    vec2 p = pos/param[1].x;
    float t = clockInfo.x;
    vec2 q = uv;
    float sheen = 1.0;
    if (style.y > 0.5) {
        // The same dock bounds apply to reflected copies.
        if (p.x > param[1].y && p.y > param[1].z &&
            p.x < style.z && p.y < style.w) return vec4(0.0);
        vec4 wave = waves(p,t,param[3],param[6]);
        q += wave.xy*vec2(0.004,0.006);
        if (min(q.x,q.y) < 0.0 || max(q.x,q.y) > 1.0) return vec4(0.0);
        sheen = 0.36 + wave.z*0.93;
    }
    vec4 ink = readPage(q);
    vec3 color = ink.rgb;
    float alpha = ink.a;
    if (style.x > 0.5) {
        if (clockInfo.y > 0.5) {
            vec3 light = radiance(p,param[2],param[3],param[4],param[5]);
            color *= vec3(0.69,0.78,0.97)+light*0.62;
        }
        float mode = clockInfo.w;
        if (mode > 0.5) {
            vec2 e = texel * 2.4;
            float sides = readPage(q+vec2(e.x,0.0)).a+readPage(q-vec2(e.x,0.0)).a
                        + readPage(q+vec2(0.0,e.y)).a+readPage(q-vec2(0.0,e.y)).a;
            if (ink.a == 0.0 && sides == 0.0) return vec4(0.0);
            float rim = max(0.0,ink.a-sides*0.25);
            float edge = min(1.0,sides*0.52)*(1.0-ink.a);
            float lum = dot(ink.rgb,vec3(0.25,0.65,0.10));
            vec2 cell = floor(q*134.0)/134.0;
            float mist = moonwakeNoise(cell*8.0+vec2(t*0.28,t*1.4));
            vec3 magic = param[5].rgb;
            if (mode < 1.5) {
                float band = abs(fract(cell.x*0.73+cell.y*0.36-t*0.39+mist*0.10)-0.5);
                float flash = 1.0-smoothstep(0.0,0.082,band);
                vec3 frost = mix(vec3(0.05,0.26,0.60),vec3(0.88,1.0,1.0),lum);
                color = mix(color,frost,0.46)+magic*(rim*1.7+flash*0.42+mist*0.13);
            } else if (mode < 2.5) {
                float fire = smoothstep(0.30,0.91,mist*0.81+q.y*0.56);
                color = color*vec3(0.94,0.48,0.35) + vec3(1.0,0.21,0.018)*fire;
                color += vec3(1.0,0.64,0.12)*(rim*2.2+fire*fire*0.71);
            } else {
                float cutoff = 0.42+0.20*sin(t*1.6);
                float veil = moonwakeNoise(floor(q*98.0)*0.122+vec2(t*0.37,-t*0.16))*0.56+q.y*0.70;
                float border = 1.0-smoothstep(0.0,0.085,abs(veil-cutoff));
                color = color*vec3(0.71,0.45,1.0)+magic*(rim+0.23+border*2.1);
                float solid = smoothstep(cutoff-0.008,cutoff+0.012,veil);
                alpha *= mix(0.24,1.0,solid);
                edge *= mix(0.50,1.0,solid);
            }
            color = mix(color,magic*1.6,step(0.03,edge));
            alpha = max(alpha,edge);
        }
    }
    return vec4(color*tint.rgb*sheen,alpha*tint.a*min(1.0,sheen));
)";
} // namespace

const std::array<rift::FragmentShader, 3> App::shaders{
    {{illuminate, shared}, {lake, shared}, {spirit, shared}}};
} // namespace project
