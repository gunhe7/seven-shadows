// 텍스처 / 프레임버퍼 / 도형 버퍼 (판 엔진과 원판 엔진이 함께 쓴다)
#pragma once
#include "gl.hpp"
#include "mesh.hpp"

// ---------------------------------------------------------------- 화면 버퍼
struct Tex { int id = 0, w = 0, h = 0; };
static int colorFmt = GL_RGBA16F, colorType = GL_HALF_FLOAT;
inline Tex makeTex(int w, int h, int ifmt, int fmt, int type, int minf, int magf) {
  Tex t{glCreateTexture(), w, h};
  glBindTexture(GL_TEXTURE_2D, t.id);
  glTexImage(0, ifmt, w, h, fmt, type);
  glTexParam(GL_TEXTURE_MIN_FILTER, minf);
  glTexParam(GL_TEXTURE_MAG_FILTER, magf);
  glTexParam(GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParam(GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  return t;
}
inline int makeFbo(const Tex& t) {
  int f = glCreateFramebuffer();
  glBindFramebuffer(GL_FRAMEBUFFER, f);
  glFramebufferTexture(GL_COLOR_ATTACHMENT0, t.id);
  return f;
}
// ---------------------------------------------------------------- 도형 버퍼
struct Inst { float pos[4], a[4], b[4], c[4]; };
struct Model {
  int vao = 0, ibuf = 0, n = 0, cap = 0;
  void upload(const Builder& b, int maxInst) {
    vao = glCreateVertexArray();
    glBindVertexArray(vao);
    int vb = glCreateBuffer(), ib = glCreateBuffer();
    glBindBuffer(GL_ARRAY_BUFFER, vb);
    glBufferData(GL_ARRAY_BUFFER, b.m.v, b.m.nv * (int)sizeof(Vtx), GL_STATIC_DRAW);
    const int st = sizeof(Vtx);
    glVertexAttrib(0, 3, st, 0, 0);
    glVertexAttrib(1, 3, st, 12, 0);
    glVertexAttrib(2, 2, st, 24, 0);
    glVertexAttrib(3, 3, st, 32, 0);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ib);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, b.m.idx, b.m.ni * 4, GL_STATIC_DRAW);
    n = b.m.ni;
    if (maxInst) instances(maxInst);
    glBindVertexArray(0);
  }
  void instances(int maxInst) {
    ibuf = glCreateBuffer(), cap = maxInst;
    glBindBuffer(GL_ARRAY_BUFFER, ibuf);
    glBufferData(GL_ARRAY_BUFFER, nullptr, maxInst * (int)sizeof(Inst), GL_DYNAMIC_DRAW);
    for (int i = 0; i < 4; i++) glVertexAttrib(4 + i, 4, sizeof(Inst), i * 16, 1);
  }
  void fill(const Inst* p, int k) const {
    if (!k) return;
    glBindBuffer(GL_ARRAY_BUFFER, ibuf);
    glBufferSubData(GL_ARRAY_BUFFER, 0, p, k * (int)sizeof(Inst));
  }
  void draw(int k) const {
    if (!k) return;
    glBindVertexArray(vao);
    glDrawElementsInstanced(GL_TRIANGLES, n, GL_UNSIGNED_INT, 0, k);
  }
};
