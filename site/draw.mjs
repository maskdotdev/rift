// Rift uses texture-corner order, including for mirrored and rotated sprites.
const vertex = `#version 300 es
layout(location=0) in vec2 position;
layout(location=1) in vec2 texcoords;
layout(location=2) in vec4 color;
uniform vec2 scale;
out vec2 uv;
out vec4 tint;
void main() {
    uv = texcoords;
    tint = color;
    gl_Position = vec4(position * scale + vec2(-1., 1.), 0., 1.);
}`;
const fragment = `#version 300 es
precision highp float;
uniform sampler2D atlas;
uniform bool coverage;
in vec2 uv;
in vec4 tint;
out vec4 color;
void main() {
    if (coverage) {
        // The reader's glyphs are oversampled. Average four bilinear taps
        // inside this display pixel, including when a glyph is rotating.
        vec2 dx = dFdx(uv) * .245;
        vec2 dy = dFdy(uv) * .245;
        float a = (texture(atlas, uv - dx - dy).a + texture(atlas, uv + dx - dy).a
                 + texture(atlas, uv - dx + dy).a + texture(atlas, uv + dx + dy).a) * .25;
        color = vec4(tint.rgb, tint.a * a);
    } else {
        color = tint * texture(atlas, uv);
    }
}`;

// The lab's RGBA atlas arrives in parts. The reader uploads one mask atlas.
export function presenter(gl, engine, uploads, reading = false) {
    const program = gl.createProgram();
    function attach(type, source) {
        const shader = gl.createShader(type);
        gl.shaderSource(shader, source);
        gl.compileShader(shader);
        gl.attachShader(program, shader);
        gl.deleteShader(shader);
    }
    attach(gl.VERTEX_SHADER, vertex);
    attach(gl.FRAGMENT_SHADER, fragment);
    gl.linkProgram(program);
    if (!gl.getProgramParameter(program, gl.LINK_STATUS))
        throw new Error(gl.getProgramInfoLog(program));
    gl.useProgram(program);
    const scale = gl.getUniformLocation(program, "scale");
    const coverage = gl.getUniformLocation(program, "coverage");
    const base = gl.createTexture();
    const textures = [null, base, base];
    gl.bindTexture(gl.TEXTURE_2D, base);
    gl.pixelStorei(gl.UNPACK_COLORSPACE_CONVERSION_WEBGL, gl.NONE);
    const heightLimit = reading ? 1536 : 512;
    if (!reading) gl.texStorage2D(gl.TEXTURE_2D, 1, gl.RGBA8, 2048, heightLimit);
    function upload(image, x, y, width, height) {
        if (image.naturalWidth !== width || image.naturalHeight !== height || x + width > 2048 || y + height > heightLimit)
            throw new Error("Unexpected texture size");
        if (reading) gl.texImage2D(gl.TEXTURE_2D, 0, gl.ALPHA, gl.ALPHA, gl.UNSIGNED_BYTE, image);
        else gl.texSubImage2D(gl.TEXTURE_2D, 0, x, y, gl.RGBA, gl.UNSIGNED_BYTE, image);
        if (gl.getError() !== gl.NO_ERROR) throw new Error("Texture upload failed");
    }
    for (const [image, x, y, width, height] of uploads) upload(image, x, y, width, height);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.LINEAR);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.LINEAR);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
    gl.enable(gl.BLEND);
    gl.blendFunc(gl.SRC_ALPHA, gl.ONE_MINUS_SRC_ALPHA);
    gl.enable(gl.SCISSOR_TEST);
    const bytes = engine.HEAPU8;
    const words = new Uint32Array(bytes.buffer);
    const floats = new Float32Array(bytes.buffer);
    const limit = engine._capacity();
    const indices = new Uint16Array(6 * limit);
    for (let i = 0, j = 0; i < 4 * limit; i += 4) {
        indices[j++] = i;
        indices[j++] = i + 1;
        indices[j++] = i + 2;
        indices[j++] = i;
        indices[j++] = i + 2;
        indices[j++] = i + 3;
    }
    gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, gl.createBuffer());
    gl.bufferData(gl.ELEMENT_ARRAY_BUFFER, indices, gl.STATIC_DRAW);
    gl.bindBuffer(gl.ARRAY_BUFFER, gl.createBuffer());
    gl.bufferData(gl.ARRAY_BUFFER, limit * 80, gl.DYNAMIC_DRAW);
    gl.enableVertexAttribArray(0);
    gl.enableVertexAttribArray(1);
    gl.enableVertexAttribArray(2);
    gl.vertexAttribPointer(0, 2, gl.FLOAT, false, 20, 0);
    gl.vertexAttribPointer(1, 2, gl.FLOAT, false, 20, 8);
    gl.vertexAttribPointer(2, 4, gl.UNSIGNED_BYTE, true, 20, 16);
    if (gl.getError() !== gl.NO_ERROR) throw new Error("WebGL setup failed");
    function page(index, image, nearest = false) {
        const tex = gl.createTexture();
        gl.bindTexture(gl.TEXTURE_2D, tex);
        gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA, gl.RGBA, gl.UNSIGNED_BYTE, image);
        const filter = nearest ? gl.NEAREST : gl.LINEAR;
        gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, filter);
        gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, filter);
        gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE);
        gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
        if (gl.getError() !== gl.NO_ERROR) {
            gl.deleteTexture(tex);
            throw new Error("Page texture upload failed");
        }
        textures[index] = tex;
    }
    function clearPictures() {
        for (const tex of textures.splice(4)) if (tex) gl.deleteTexture(tex);
    }
    function draw(address, w, h) {
        const frame = address >>> 2;
        const count = words[frame + 1],
            batches = words[frame + 3],
            s = floats[frame + 4];
        gl.viewport(0, 0, w, h);
        gl.uniform2f(scale, (2 * s) / w, (-2 * s) / h);
        gl.bufferSubData(gl.ARRAY_BUFFER, 0, bytes, words[frame], count * 80);
        let b = words[frame + 2] >>> 2;
        let bound = 0;
        for (let n = 0; n < batches; ++n, b += 7) {
            const index = words[b + 6] & 0xffff;
            if (index !== bound) {
                if (!textures[index]) throw new Error("Missing page texture");
                gl.bindTexture(gl.TEXTURE_2D, textures[index]);
                if (reading) gl.uniform1i(coverage, index === 2);
                bound = index;
            }
            const x = Math.floor(floats[b] * s),
                y = Math.floor(floats[b + 1] * s);
            const endX = Math.ceil((floats[b] + floats[b + 2]) * s);
            const endY = Math.ceil((floats[b + 1] + floats[b + 3]) * s);
            gl.scissor(x, h - endY, endX - x, endY - y);
            gl.drawElements(gl.TRIANGLES, words[b + 5] * 6, gl.UNSIGNED_SHORT, words[b + 4] * 12);
        }
    }
    return { draw, page, clearPictures, items: (image) => upload(image, 0, 256, 1024, 256) };
}
