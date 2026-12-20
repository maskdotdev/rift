// Optional WebGL 2 pass. A record is three original mark words and one
// transform word. All instances share one preallocated upload and one draw.
const vertex = `#version 300 es
precision highp float;
precision highp int;
layout(location = 0) in uvec4 record;
uniform vec2 viewport;
out vec2 uv;
flat out vec4 ink;
flat out int radial;
void main() {
  vec2 offset = vec2(int(record.x << 16u) >> 16, int(record.x) >> 16);
  vec2 size = vec2(record.y & 255u, (record.y >> 8u) & 255u);
  vec2 origin = vec2(record.w & 16383u, (record.w >> 14u) & 16383u) - 8192.0;
  float scale = float(1u + (record.w >> 28u));
  uv = vec2(gl_VertexID & 1, gl_VertexID >> 1);
  vec2 point = origin + (offset + uv * size) * scale;
  gl_Position = vec4((point / viewport * 2.0 - 1.0) * vec2(1.0, -1.0), 0.0, 1.0);
  ink = vec4((record.z >> 16u) & 255u, (record.z >> 8u) & 255u,
             record.z & 255u, (record.y >> 16u) & 255u) / 255.0;
  radial = int(record.y >> 24u);
}`;
const fragment = `#version 300 es
precision highp float;
precision highp int;
in vec2 uv;
flat in vec4 ink;
flat in int radial;
out vec4 color;
void main() {
  float alpha = ink.a;
  if (radial != 0) {
    vec2 p = (floor(uv * 48.0) + 0.5) / 24.0 - 1.0;
    float r = dot(p, p);
    float f = max(0.0, 1.0 - r);
    alpha *= floor(255.0 * f * f * f / (1.0 + 2.0 * r) + 0.5) / 255.0;
  }
  color = vec4(ink.rgb * alpha, alpha);
}`;

function attach(gl, program, stage, code) {
  const shader = gl.createShader(stage);
  if (!shader) throw new Error('Cannot create FX shader');
  try {
    gl.shaderSource(shader, code);
    gl.compileShader(shader);
    if (!gl.getShaderParameter(shader, gl.COMPILE_STATUS)) throw new Error(gl.getShaderInfoLog(shader));
    gl.attachShader(program, shader);
  } finally {
    gl.deleteShader(shader);
  }
}

// Use a dedicated context, or call between engine passes and rebind host
// state afterwards. Draws over the bound framebuffer without clearing it.
export function createBatch(gl, capacity = 12288) {
  if (!Number.isInteger(capacity) || capacity < 1 || capacity > 1048576)
    throw new RangeError('Invalid FX batch capacity');
  const staging = new Uint32Array(capacity * 4);
  let alive = true, building = false, count = 0, width = 0, height = 0;
  const program = gl.createProgram();
  const vao = gl.createVertexArray();
  const vbo = gl.createBuffer();
  let viewport;
  function dispose() {
    if (!alive) return;
    alive = building = false;
    gl.deleteVertexArray(vao);
    gl.deleteBuffer(vbo);
    gl.deleteProgram(program);
  }
  try {
    if (!program || !vao || !vbo) throw new Error('Cannot create FX batch');
    attach(gl, program, gl.VERTEX_SHADER, vertex);
    attach(gl, program, gl.FRAGMENT_SHADER, fragment);
    gl.linkProgram(program);
    if (!gl.getProgramParameter(program, gl.LINK_STATUS)) throw new Error(gl.getProgramInfoLog(program));
    viewport = gl.getUniformLocation(program,'viewport');
    if (viewport === null) throw new Error('Missing FX viewport');
    gl.bindVertexArray(vao);
    gl.bindBuffer(gl.ARRAY_BUFFER, vbo);
    gl.bufferData(gl.ARRAY_BUFFER, staging.byteLength, gl.DYNAMIC_DRAW);
    if (gl.getBufferParameter(gl.ARRAY_BUFFER, gl.BUFFER_SIZE) !== staging.byteLength)
      throw new Error('Could not reserve FX buffer');
    gl.vertexAttribIPointer(0, 4, gl.UNSIGNED_INT, 16, 0);
    gl.enableVertexAttribArray(0);
    gl.vertexAttribDivisor(0,1);
    gl.bindVertexArray(null);
  } catch (error) {
    dispose();
    throw error;
  }
  return Object.freeze({
    begin(w = gl.drawingBufferWidth, h = gl.drawingBufferHeight) {
      building = false;
      count = 0;
      if (!alive || gl.isContextLost()) throw new Error('Recreate the FX batch');
      if (!Number.isInteger(w) || !Number.isInteger(h) || w < 1 || h < 1 || w > 16384 || h > 16384)
        throw new RangeError('Invalid FX viewport');
      width = w;
      height = h;
      building = true;
    },
    add(fx, x, y, scale = 1, layer = 'all') {
      if (!building) throw new Error('Call begin first');
      // Any rejection invalidates this entire pass, including queued effects.
      building = false;
      if (!Number.isInteger(x) || !Number.isInteger(y) || x < -8192 || x > 8191 || y < -8192 || y > 8191 ||
          !Number.isInteger(scale) || scale < 1 || scale > 16) throw new RangeError('Invalid FX transform');
      const words = fx.words;
      let start = 0, end = fx.count;
      switch (layer) {
        case 'all': break;
        case 'ground': end = fx.groundEnd; break;
        case 'body': start = fx.groundEnd; end = fx.bodyEnd; break;
        case 'front': start = fx.bodyEnd; break;
        default: throw new RangeError('Invalid layer');
      }
      if (fx.omitted || !Number.isInteger(start) || !Number.isInteger(end) || start < 0 || end < start ||
          end * 3 > words.length || count + end - start > capacity) throw new RangeError('Incomplete FX pass');
      const transform = (x + 8192) | ((y + 8192) << 14) | ((scale - 1) << 28);
      let i = count * 4;
      for (let j = 3 * start; j < 3 * end; j += 3) {
        staging[i++] = words[j];
        staging[i++] = words[j+1];
        staging[i++] = words[j+2];
        staging[i++] = transform;
      }
      count += end - start;
      building = true;
    },
    draw() {
      if (!building || !alive || gl.isContextLost()) throw new Error('No complete FX pass');
      building = false;
      if (!count) return 0;
      gl.useProgram(program);
      gl.bindVertexArray(vao);
      gl.bindBuffer(gl.ARRAY_BUFFER,vbo);
      gl.bufferSubData(gl.ARRAY_BUFFER,0,staging,0,count*4);
      gl.viewport(0,0,width,height);
      gl.uniform2f(viewport,width,height);
      gl.disable(gl.DEPTH_TEST);
      gl.disable(gl.CULL_FACE);
      gl.disable(gl.SCISSOR_TEST);
      gl.disable(gl.STENCIL_TEST);
      gl.colorMask(true,true,true,true);
      gl.enable(gl.BLEND);
      gl.blendEquation(gl.FUNC_ADD);
      gl.blendFunc(gl.ONE,gl.ONE_MINUS_SRC_ALPHA);
      gl.drawArraysInstanced(gl.TRIANGLE_STRIP,0,4,count);
      return count;
    },
    dispose
  });
}
