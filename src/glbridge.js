// C++ (WebAssembly) 와 WebGL2 를 잇는 공용 연결. board3d.js 와 forge.js 가 함께 쓴다.

/** C++ 가 부르는 WebGL 함수들. 객체는 번호로 바꿔 넘긴다 */
export function glImports(gl, memory) {
  if (import.meta.env.NATIVE) return globalThis.nativeGl(gl); // 윈도우 프로그램: 그림판의 번호를 그대로 쓴다
  const objs = [null];
  const put = (o) => objs.push(o) - 1;
  const del = (i) => {
    const o = objs[i];
    objs[i] = null;
    return o;
  };
  const fresh = new Map(); // 아직 확인하지 않은 프로그램 -> 셰이더 둘
  const dec = new TextDecoder();
  const str = (p, n) => dec.decode(new Uint8Array(memory(), p, n));
  const par = gl.getExtension('KHR_parallel_shader_compile');
  /** 맡겨 둔 셰이더가 모두 준비될 때까지 화면을 멈추지 않고 기다린다 */
  async function settled() {
    const done = (p) => gl.getProgramParameter(objs[p], par.COMPLETION_STATUS_KHR);
    while (par && !gl.isContextLost() && ![...fresh.keys()].every(done)) await new Promise((r) => setTimeout(r, 30));
  }
  const aniso = gl.getExtension('EXT_texture_filter_anisotropic');
  const env = {
    createShader: (type) => put(gl.createShader(type)),
    shaderSource(sh, a, an, b, bn) {
      gl.shaderSource(objs[sh], str(a, an) + str(b, bn));
      gl.compileShader(objs[sh]);
    },
    createProgram(vs, fs) {
      const p = gl.createProgram();
      gl.attachShader(p, objs[vs]);
      gl.attachShader(p, objs[fs]);
      gl.linkProgram(p); // 결과는 처음 쓸 때 묻는다: 여러 개를 맡겨 두면 그래픽 드라이버가 동시에 준비한다
      const id = put(p);
      fresh.set(id, [vs, fs]);
      return id;
    },
    useProgram: (p) => gl.useProgram(objs[p]),
    uniformLocation(p, s, n) {
      if (fresh.has(p)) {
        const [vs, fs] = fresh.get(p);
        fresh.delete(p);
        if (!gl.getProgramParameter(objs[p], gl.LINK_STATUS))
          throw new Error(`셰이더 오류: ${gl.getShaderInfoLog(objs[vs]) || ''} ${gl.getShaderInfoLog(objs[fs]) || ''} ${gl.getProgramInfoLog(objs[p]) || ''}`);
      }
      const u = gl.getUniformLocation(objs[p], str(s, n));
      return u ? put(u) : 0;
    },
    uniform1i: (u, v) => gl.uniform1i(objs[u], v),
    uniform1f: (u, v) => gl.uniform1f(objs[u], v),
    uniform2f: (u, a, b) => gl.uniform2f(objs[u], a, b),
    uniform3f: (u, a, b, c) => gl.uniform3f(objs[u], a, b, c),
    uniform4f: (u, a, b, c, d) => gl.uniform4f(objs[u], a, b, c, d),
    uniformMatrix: (u, p) => gl.uniformMatrix4fv(objs[u], false, new Float32Array(memory(), p, 16)),
    uniformMatrices: (u, p, n) => gl.uniformMatrix4fv(objs[u], false, new Float32Array(memory(), p, 16 * n)),
    createBuffer: () => put(gl.createBuffer()),
    bindBuffer: (t, b) => gl.bindBuffer(t, objs[b]),
    bufferData: (t, p, n, usage) => (p ? gl.bufferData(t, new Uint8Array(memory(), p, n), usage) : gl.bufferData(t, n, usage)),
    bufferSubData: (t, off, p, n) => gl.bufferSubData(t, off, new Uint8Array(memory(), p, n)),
    createVertexArray: () => put(gl.createVertexArray()),
    bindVertexArray: (v) => gl.bindVertexArray(objs[v]),
    vertexAttrib(loc, size, stride, off, div) {
      gl.enableVertexAttribArray(loc);
      gl.vertexAttribPointer(loc, size, gl.FLOAT, false, stride, off);
      if (div) gl.vertexAttribDivisor(loc, div);
    },
    vertexAttribN(loc, size, type, stride, off) {
      gl.enableVertexAttribArray(loc);
      gl.vertexAttribPointer(loc, size, type, true, stride, off);
    },
    drawElementsInstanced: (m, n, t, off, k) => gl.drawElementsInstanced(m, n, t, off, k),
    drawArraysInstanced: (m, first, n, k) => gl.drawArraysInstanced(m, first, n, k),
    createTexture: () => put(gl.createTexture()),
    deleteTexture: (t) => gl.deleteTexture(del(t)),
    activeTexture: (i) => gl.activeTexture(gl.TEXTURE0 + i),
    bindTexture: (t, id) => gl.bindTexture(t, objs[id]),
    texImage: (lv, ifmt, w, h, fmt, type) => gl.texImage2D(gl.TEXTURE_2D, lv, ifmt, w, h, 0, fmt, type, null),
    texFloat: (ifmt, w, h, p) => gl.texImage2D(gl.TEXTURE_2D, 0, ifmt, w, h, 0, gl.RGBA, gl.FLOAT, new Float32Array(memory(), p, w * h * 4)),
    texParam: (k, v) => gl.texParameteri(gl.TEXTURE_2D, k, v),
    texAniso: (v) => aniso && gl.texParameterf(gl.TEXTURE_2D, aniso.TEXTURE_MAX_ANISOTROPY_EXT, Math.min(v, gl.getParameter(aniso.MAX_TEXTURE_MAX_ANISOTROPY_EXT))),
    generateMipmap: () => gl.generateMipmap(gl.TEXTURE_2D),
    createFramebuffer: () => put(gl.createFramebuffer()),
    deleteFramebuffer: (f) => gl.deleteFramebuffer(del(f)),
    bindFramebuffer: (t, f) => gl.bindFramebuffer(t, objs[f]),
    framebufferTexture: (att, t) => gl.framebufferTexture2D(gl.FRAMEBUFFER, att, gl.TEXTURE_2D, objs[t], 0),
    createRenderbuffer: () => put(gl.createRenderbuffer()),
    deleteRenderbuffer: (r) => gl.deleteRenderbuffer(del(r)),
    renderbufferStorage(r, samples, fmt, w, h) {
      gl.bindRenderbuffer(gl.RENDERBUFFER, objs[r]);
      const most = gl.getInternalformatParameter(gl.RENDERBUFFER, fmt, gl.SAMPLES);
      gl.renderbufferStorageMultisample(gl.RENDERBUFFER, Math.min(samples, most && most.length ? most[0] : 0), fmt, w, h);
    },
    framebufferRenderbuffer: (att, r) => gl.framebufferRenderbuffer(gl.FRAMEBUFFER, att, gl.RENDERBUFFER, objs[r]),
    drawBuffers: (n) => gl.drawBuffers(n ? Array.from({ length: n }, (_, i) => gl.COLOR_ATTACHMENT0 + i) : [gl.NONE]),
    blitFramebuffer(src, dst, w, h) {
      gl.bindFramebuffer(gl.READ_FRAMEBUFFER, objs[src]);
      gl.bindFramebuffer(gl.DRAW_FRAMEBUFFER, objs[dst]);
      gl.blitFramebuffer(0, 0, w, h, 0, 0, w, h, gl.COLOR_BUFFER_BIT, gl.NEAREST);
    },
    viewport: (w, h) => gl.viewport(0, 0, w, h),
    enable: (c) => gl.enable(c),
    disable: (c) => gl.disable(c),
    depthMask: (v) => gl.depthMask(!!v),
    colorMask: (v) => gl.colorMask(!!v, !!v, !!v, !!v),
    blendFunc: (s, d) => gl.blendFunc(s, d),
    cullFace: (m) => gl.cullFace(m),
    polygonOffset: (a, b) => gl.polygonOffset(a, b),
    clear(r, g, b, a, mask) {
      gl.clearColor(r, g, b, a);
      gl.clear(mask);
    },
  };
  return { env, put, del, settled };
}
