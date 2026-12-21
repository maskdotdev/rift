// Rift material for an individual font mask. The colour stops come from the
// same Cue as the mark sampler. No wall clock or previous framebuffer is read.
export const ink = `#version 300 es
precision highp float;
uniform sampler2D atlas;
uniform vec4 param[8];
in vec2 uv;
in vec2 local;
in vec4 tint;
out vec4 color;

vec2 origin, span, pad, aspect;
vec3 rim, shade, mid, bright, pale, core;
float time, life, seed, amount, fine;

// Sample the glyph's own texels, even for flame trails and distorted shards
// outside the glyph. Never reach into another letter on the packed page.
float mask(vec2 p) {
    vec2 q = clamp(p, pad, 1.0 - pad);
    float alpha = texture(atlas, origin + q * span).a;
    vec2 edge = clamp((min(p, 1.0-p) / pad + 1.0) * .5, 0.0, 1.0);
    return alpha * edge.x * edge.y;
}
float coverage(vec2 p, vec2 dx, vec2 dy) {
    return .25 * (mask(p - dx - dy) + mask(p + dx - dy)
                + mask(p - dx + dy) + mask(p + dx + dy));
}
float hash(vec2 v) {
    vec3 q = fract(v.xyx * vec3(.1031, .1030, .0973));
    q += dot(q, q.yzx + 33.33);
    return fract((q.x + q.y) * q.z);
}
float noise(vec2 p) {
    vec2 c = floor(p), f = fract(p);
    f = f*f*(3.0-2.0*f);
    return mix(mix(hash(c), hash(c+vec2(1,0)), f.x),
               mix(hash(c+vec2(0,1)), hash(c+vec2(1,1)), f.x), f.y);
}

// Straight-alpha layers. On the boundary of the wave the original colour
// and coverage come back together, including holes and hairline serifs.
vec4 over(vec4 top, vec4 base) {
    float a = base.a * (1.0 - top.a);
    return vec4((top.rgb * top.a + base.rgb * a) / max(.00001, top.a + a), top.a + a);
}
vec4 burn(vec2 p, vec2 q, float a, float edge, float halo) {
    // A char front eats into the top of each stroke. Hot cracks advance
    // more slowly than the tongues rising from the same burning contour.
    float ash = noise(q * 9.0 + seed);
    float fleck = noise(q * 24.0 - seed);
    float cut = p.y + (ash - .5) * .62 + (fleck - .5) * .18 - .22 * life;
    float hot = 1.0 - smoothstep(.0, .53, abs(cut - .055));
    float heat = clamp(.21 + .53 * hot + .35 * edge + .51 * (fleck - .5) + .14 * fine, 0.0, 1.0);
    vec3 coal = mix(rim * .47, shade, smoothstep(.0, .31, heat));
    coal = mix(coal, mid, smoothstep(.22, .53, heat));
    coal = mix(coal, bright, smoothstep(.49, .78, heat));
    coal = mix(coal, core, smoothstep(.74, 1., heat));
    float charred = a * smoothstep(-.045, .026, cut);
    // Advect a copy of the source mask upward. The sampling ray follows
    // the heat current, so a tongue can only grow from actual ink.
    vec2 f = vec2(q.x * 6.7 + seed, q.y * 2.7 + time * 4.6);
    float n = noise(f) * .69 + noise(f * 2.6) * .31;
    float lift = (.54 + .83 * (1.0-life)) * (.36 + .85 * n);
    float flame = 0.0;
    for (int i = 1; i <= 9; ++i) {
        float k = float(i) / 9.0;
        vec2 ray = vec2((n - .5) * .48 * k * aspect.x, lift * k);
        flame = max(flame, mask(p + ray) * (1.0 - .86 * k));
    }
    float fuel = flame + n * .86 - .56;
    float fire = smoothstep(.035, .43, fuel) * (1.0 - smoothstep(.27, .85, p.y));
    vec3 tongue = mix(shade, mid, smoothstep(.12, .44, fuel));
    tongue = mix(tongue, bright, smoothstep(.42, .74, fuel));
    tongue = mix(tongue, pale, smoothstep(.72, .97, fuel));
    return over(vec4(coal, charred), over(vec4(tongue, fire), vec4(mid, .68 * halo)));
}
vec4 freeze(vec2 p, vec2 q, float a, float edge, float halo, float cap) {
    // Triangular facets refract the ice. A travelling glint catches each
    // fracture. Snow sits on the upward-facing parts of the outline.
    vec2 cell = vec2(q.x * 4.6 + q.y * 2.2, q.y * 4.6 - q.x * 1.4) + seed;
    vec2 f = fract(cell);
    float split = f.x + f.y - 1.0;
    float facet = hash(floor(cell) + step(0.0, split) * 17.0);
    float crack = 1.0 - smoothstep(.016, .095, abs(split));
    float shine = 1.0 - smoothstep(.0, .12, abs(q.x + q.y * .42 - 2.2 * life + .36));
    float frost = clamp(.63 - p.y * .49 + facet * .49 + crack * .19 + shine * .62, .0, 1.);
    vec3 ice = mix(shade, mid, smoothstep(.12, .46, frost));
    ice = mix(ice, pale, smoothstep(.41, .85, frost));
    ice = mix(ice, core, clamp(cap + .43 * edge, .0, 1.));
    // A taper grows down from the underside of a stem or crossbar.
    float x = q.x * 3.7 + seed;
    float k = hash(vec2(floor(x), seed));
    float len = (.10 + .67 * k * k) * smoothstep(.04, .44, life);
    float distance = abs(fract(x)-.5);
    float tip = 0.0;
    for (int i = 1; i <= 8; ++i) {
        float t = float(i) * .125;
        float root = mask(p - vec2(0., len * t));
        tip = max(tip, root * (1.0 - smoothstep(.01, .10, distance - .28 * (1.0 - t))));
    }
    vec3 crystal = mix(mid, pale, step(.5, fract(x)));
    vec4 icicle = vec4(mix(crystal, core, smoothstep(.3, .41, distance)), tip * .93);
    return over(vec4(ice, a), over(icicle, vec4(mix(shade, bright, cap), halo * .86)));
}
vec4 charge(vec2 p, vec2 q, float a, float edge, float halo) {
    // The moving high voltage band splits around the glyph's counters.
    float stepTime = floor(time / .078);
    float phase = hash(vec2(stepTime, seed));
    float field = noise(vec2(q.x * 6.0 + seed, stepTime));
    float y = .13 + phase * .65 + .52 * (field - .5);
    float arc = 1.0 - smoothstep(.021, .094, abs(p.y - y));
    float current = .5 + .5 * sin(13.0 * q.x + q.y * 8.0 - time * 34.0 + seed * 4.0);
    vec3 ink = mix(shade, bright, .47 + .53 * current);
    ink = mix(ink, core, clamp(.86 * edge + arc + .18 * current, 0., 1.));
    return over(vec4(ink, a), vec4(mix(shade, mid, current), halo * .97));
}
vec4 eclipse(vec2 p, vec2 q, float a, float edge, float halo) {
    // Separate the face along a slanted fault, leaving islands of ink
    // rimmed by the violet light of the eclipse.
    float field = noise(q * 6.0 + seed) * .75 + noise(q * 17.0 - seed) * .25;
    float band = p.y + q.x * .32 + (field - .5) * .47 - (.25 + .39 * life);
    float border = 1.0 - smoothstep(.03, .17, abs(band));
    float cut = smoothstep(.007, .066, abs(band));
    vec3 body = mix(rim, mid, smoothstep(.12, .78, field));
    body = mix(body, bright, edge);
    body += vec3(.32, .21, .45) * step(.966, hash(floor(q * 18. + seed)));
    body = mix(body, pale, clamp(border + edge * edge * .48, .0, 1.));
    return over(vec4(body, a * cut), vec4(mid, halo * .84));
}

void main() {
    vec2 atlasSize = vec2(textureSize(atlas, 0));
    // Every Rift quad has four corners in texture order. The derivatives
    // of its local coordinates and UVs have the same rotation and scale.
    vec2 tile = max(vec2(1.), round(atlasSize * fwidth(uv) / max(fwidth(local), vec2(.000001))));
    span = tile / atlasSize;
    origin = round(uv * atlasSize - local * tile) / atlasSize;
    pad = .5 / tile;
    aspect = vec2(tile.y / tile.x, 1.);
    vec2 p = (local - .5) * param[7].xy + .5;
    vec2 q = p / aspect;
    int kind = int(param[0].x);
    time = param[0].y;
    life = param[0].z;
    seed = hash(origin * 917.0) * 19.0;
    amount = tint.a;
    rim = param[1].rgb; shade = param[2].rgb; mid = param[3].rgb;
    bright = param[4].rgb; pale = param[5].rgb; core = param[6].rgb;

    fine = 1. - smoothstep(48., 72., tile.y);
    vec2 dx = dFdx(p) * .245;
    vec2 dy = dFdy(p) * .245;
    float original = coverage(p, dx, dy);
    if (kind == 2) {
        float j = hash(vec2(floor(p.y * 9.), floor(time / .078) + seed));
        p.x += (.5 - j) * aspect.x * (.03 + .17 * (1.-life)) * amount;
    } else if (kind == 3) {
        float tear = p.y + q.x * .32 - (.25 + .39 * life);
        p.x += sign(tear) * aspect.x * (.039 + .063 * sin(3.14159 * life)) * amount;
    }
    float a = kind < 2 ? original : coverage(p, dx, dy);
    vec2 d = .048 * aspect;
    float up = mask(p - vec2(0.,d.y));
    float down = mask(p + vec2(0.,d.y));
    float left = mask(p - vec2(d.x,0.));
    float right = mask(p + vec2(d.x,0.));
    float edge = 1. - min(min(left, right), min(up, down));
    float halo = max(max(left, right), max(up, down));
    vec4 v;
    if (kind == 0) v = burn(p, q, a, edge, halo);
    else if (kind == 1) v = freeze(p, q, a, edge, halo, 1.-up);
    else if (kind == 2) v = charge(p, q, a, edge, halo);
    else v = eclipse(p, q, a, edge, halo);
    // A narrow dark keyline keeps the strokes legible even in the
    // brightest part of the burst. It disappears as the impact cools.
    vec2 w = vec2(.094) * aspect;
    float reach = max(max(mask(p + vec2(w.x, 0.)), mask(p - vec2(w.x, 0.))),
                      max(mask(p + vec2(0., w.y)), mask(p - vec2(0., w.y))));
    reach = max(reach, max(mask(p + w * .67), mask(p - w * .67)));
    float shadow = .96 * (1. - smoothstep(.33, .82, life));
    v = over(v, vec4(rim * .23, reach * shadow));
    float alpha = mix(original, v.a, amount);
    vec3 rgb = mix(tint.rgb * original, v.rgb * v.a, amount) / max(alpha, .00001);
    color = vec4(rgb, alpha);
}`;
