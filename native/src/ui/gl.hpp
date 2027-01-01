// OpenGL 4.3. 윈도우에 들어 있는 것만 쓰고, 함수의 자리는 켤 때 찾는다
#pragma once
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <GL/gl.h>
#include <GL/glext.h>
#include <GL/wglext.h>
#undef near
#undef far
#include "base.hpp"

#define GL_LIST(X) \
  X(PFNGLCREATESHADERPROC, glCreateShader) X(PFNGLGETSHADERSOURCEPROC, glGetShaderSource) X(PFNGLSHADERSOURCEPROC, glShaderSource) X(PFNGLCOMPILESHADERPROC, glCompileShader) X(PFNGLGETSHADERIVPROC, glGetShaderiv) X(PFNGLGETSHADERINFOLOGPROC, glGetShaderInfoLog) \
  X(PFNGLDELETESHADERPROC, glDeleteShader) X(PFNGLCREATEPROGRAMPROC, glCreateProgram) X(PFNGLATTACHSHADERPROC, glAttachShader) X(PFNGLLINKPROGRAMPROC, glLinkProgram) X(PFNGLGETPROGRAMIVPROC, glGetProgramiv) X(PFNGLGETPROGRAMINFOLOGPROC, glGetProgramInfoLog) \
  X(PFNGLUSEPROGRAMPROC, glUseProgram) X(PFNGLGETACTIVEUNIFORMPROC, glGetActiveUniform) X(PFNGLGETUNIFORMLOCATIONPROC, glGetUniformLocation) X(PFNGLBINDATTRIBLOCATIONPROC, glBindAttribLocation) \
  X(PFNGLPROGRAMBINARYPROC, glProgramBinary) X(PFNGLGETPROGRAMBINARYPROC, glGetProgramBinary) X(PFNGLPROGRAMPARAMETERIPROC, glProgramParameteri) \
  X(PFNGLUNIFORM1FPROC, glUniform1f) X(PFNGLUNIFORM2FPROC, glUniform2f) X(PFNGLUNIFORM3FPROC, glUniform3f) X(PFNGLUNIFORM4FPROC, glUniform4f) X(PFNGLUNIFORM1IPROC, glUniform1i) \
  X(PFNGLUNIFORM2FVPROC, glUniform2fv) X(PFNGLUNIFORM3FVPROC, glUniform3fv) X(PFNGLUNIFORM4FVPROC, glUniform4fv) X(PFNGLUNIFORMMATRIX4FVPROC, glUniformMatrix4fv) \
  X(PFNGLGENVERTEXARRAYSPROC, glGenVertexArrays) X(PFNGLBINDVERTEXARRAYPROC, glBindVertexArray) X(PFNGLGENBUFFERSPROC, glGenBuffers) X(PFNGLBINDBUFFERPROC, glBindBuffer) X(PFNGLBUFFERDATAPROC, glBufferData) X(PFNGLBUFFERSUBDATAPROC, glBufferSubData) X(PFNGLDELETEBUFFERSPROC, glDeleteBuffers) \
  X(PFNGLENABLEVERTEXATTRIBARRAYPROC, glEnableVertexAttribArray) X(PFNGLVERTEXATTRIBPOINTERPROC, glVertexAttribPointer) X(PFNGLVERTEXATTRIBIPOINTERPROC, glVertexAttribIPointer) X(PFNGLVERTEXATTRIBDIVISORPROC, glVertexAttribDivisor) X(PFNGLVERTEXATTRIB1FPROC, glVertexAttrib1f) \
  X(PFNGLDRAWELEMENTSINSTANCEDPROC, glDrawElementsInstanced) X(PFNGLDRAWARRAYSINSTANCEDPROC, glDrawArraysInstanced) X(PFNGLACTIVETEXTUREPROC, glActiveTexture) X(PFNGLGENERATEMIPMAPPROC, glGenerateMipmap) X(PFNGLCOMPRESSEDTEXIMAGE2DPROC, glCompressedTexImage2D) \
  X(PFNGLGENFRAMEBUFFERSPROC, glGenFramebuffers) X(PFNGLBINDFRAMEBUFFERPROC, glBindFramebuffer) X(PFNGLFRAMEBUFFERTEXTURE2DPROC, glFramebufferTexture2D) X(PFNGLFRAMEBUFFERRENDERBUFFERPROC, glFramebufferRenderbuffer) X(PFNGLDELETEFRAMEBUFFERSPROC, glDeleteFramebuffers) X(PFNGLBLITFRAMEBUFFERPROC, glBlitFramebuffer) X(PFNGLDRAWBUFFERSPROC, glDrawBuffers) X(PFNGLCHECKFRAMEBUFFERSTATUSPROC, glCheckFramebufferStatus) \
  X(PFNGLGENRENDERBUFFERSPROC, glGenRenderbuffers) X(PFNGLBINDRENDERBUFFERPROC, glBindRenderbuffer) X(PFNGLRENDERBUFFERSTORAGEMULTISAMPLEPROC, glRenderbufferStorageMultisample) X(PFNGLDELETERENDERBUFFERSPROC, glDeleteRenderbuffers) X(PFNGLGETINTERNALFORMATIVPROC, glGetInternalformativ) \
  X(PFNGLGENQUERIESPROC, glGenQueries) X(PFNGLBEGINQUERYPROC, glBeginQuery) X(PFNGLENDQUERYPROC, glEndQuery) X(PFNGLGETQUERYOBJECTUI64VPROC, glGetQueryObjectui64v) X(PFNGLGETQUERYOBJECTUIVPROC, glGetQueryObjectuiv) \
  X(PFNGLBLENDFUNCSEPARATEPROC, glBlendFuncSeparate) X(PFNGLBLENDCOLORPROC, glBlendColor) X(PFNGLBLENDEQUATIONPROC, glBlendEquation) X(PFNGLDEBUGMESSAGECALLBACKPROC, glDebugMessageCallback)
#define X(T, n) inline T n = nullptr;
GL_LIST(X)
#undef X

inline PROC glFind(const char *n) {
  PROC p = wglGetProcAddress(n);
  if (!p || p == (PROC)1 || p == (PROC)2 || p == (PROC)3 || p == (PROC)-1) p = GetProcAddress(GetModuleHandleW(L"opengl32.dll"), n);
  return p;
}
inline void glLoadAll() {
#define X(T, n) if (!(n = (T)(void *)glFind(#n))) throw std::runtime_error("그래픽 드라이버에 없는 기능: " #n);
  GL_LIST(X)
#undef X
}

/** 셰이더 한 벌. 유니폼의 자리는 이름으로 찾아 둔다 */
struct Program {
  GLuint id = 0;
  std::unordered_map<string, GLint> u;
  GLint at(const char *n) const { const auto f = u.find(n); return f == u.end() ? -1 : f->second; }
  void use() const { glUseProgram(id); }
  void f1(const char *n, double v) const { glUniform1f(at(n), (float)v); }
  void f2(const char *n, double a, double b) const { glUniform2f(at(n), (float)a, (float)b); }
  void f3(const char *n, V3 v) const { glUniform3f(at(n), (float)v.x, (float)v.y, (float)v.z); }
  void f4(const char *n, double a, double b, double c, double d) const { glUniform4f(at(n), (float)a, (float)b, (float)c, (float)d); }
  void i1(const char *n, int v) const { glUniform1i(at(n), v); }
  void m4(const char *n, const M4 &m) const { glUniformMatrix4fv(at(n), 1, GL_FALSE, m.m); }
};

struct Tex { GLuint id = 0; int w = 0, h = 0; };
inline void bindTex(int unit, GLuint t) { glActiveTexture(GL_TEXTURE0 + unit), glBindTexture(GL_TEXTURE_2D, t); }
inline Tex makeTex(int w, int h, GLint ifmt, GLenum fmt, GLenum type, GLint min = GL_LINEAR, GLint wrap = GL_CLAMP_TO_EDGE, GLint mag = GL_LINEAR, const void *px = nullptr) {
  Tex t{0, w, h};
  glGenTextures(1, &t.id), glBindTexture(GL_TEXTURE_2D, t.id);
  glTexImage2D(GL_TEXTURE_2D, 0, ifmt, w, h, 0, fmt, type, px);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, min), glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, mag);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrap), glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrap);
  return t;
}
inline GLuint makeFbo(std::initializer_list<GLuint> ts) {
  GLuint f;
  glGenFramebuffers(1, &f), glBindFramebuffer(GL_FRAMEBUFFER, f);
  GLenum list[4], n = 0;
  for (GLuint t : ts) glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0 + n, GL_TEXTURE_2D, t, 0), list[n] = GL_COLOR_ATTACHMENT0 + n, n++;
  if (n > 1) glDrawBuffers((GLsizei)n, list);
  return f;
}
constexpr GLenum ANISOTROPY = 0x84FE;
