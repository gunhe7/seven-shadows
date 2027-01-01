// WebGL2 함수 선언: 실제 구현은 src/board3d.js 가 넘겨준다 (객체는 정수 번호로 주고받는다)
#pragma once

#ifndef JS // 윈도우 프로그램에서는 native/src/scene 이 먼저 정한다
#define JS(name) extern "C" __attribute__((import_module("env"), import_name(#name)))
#endif

JS(createShader) int glCreateShader(int type);
JS(shaderSource) void glShaderSource(int sh, const char* a, int an, const char* b, int bn);
JS(createProgram) int glCreateProgram(int vs, int fs);
JS(useProgram) void glUseProgram(int p);
JS(uniformLocation) int glUniformLocation(int p, const char* s, int n);
JS(uniform1i) void glUniform1i(int u, int v);
JS(uniform1f) void glUniform1f(int u, float v);
JS(uniform2f) void glUniform2f(int u, float a, float b);
JS(uniform3f) void glUniform3f(int u, float a, float b, float c);
JS(uniform4f) void glUniform4f(int u, float a, float b, float c, float d);
JS(uniformMatrix) void glUniformMatrix(int u, const float* m);
JS(createBuffer) int glCreateBuffer();
JS(bindBuffer) void glBindBuffer(int target, int b);
JS(bufferData) void glBufferData(int target, const void* p, int n, int usage);
JS(bufferSubData) void glBufferSubData(int target, int off, const void* p, int n);
JS(createVertexArray) int glCreateVertexArray();
JS(bindVertexArray) void glBindVertexArray(int v);
JS(vertexAttrib) void glVertexAttrib(int loc, int size, int stride, int off, int divisor);
JS(vertexAttribN) void glVertexAttribN(int loc, int size, int type, int stride, int off); // 정수를 0..1 / -1..1 로 읽는 자리
JS(drawElementsInstanced) void glDrawElementsInstanced(int mode, int n, int type, int off, int inst);
JS(drawArraysInstanced) void glDrawArraysInstanced(int mode, int first, int n, int inst);
JS(createTexture) int glCreateTexture();
JS(deleteTexture) void glDeleteTexture(int t);
JS(activeTexture) void glActiveTexture(int unit);
JS(bindTexture) void glBindTexture(int target, int t);
JS(texImage) void glTexImage(int level, int ifmt, int w, int h, int fmt, int type);
JS(texParam) void glTexParam(int name, int v);
JS(texAniso) void glTexAniso(float v);
JS(generateMipmap) void glGenerateMipmap();
JS(createFramebuffer) int glCreateFramebuffer();
JS(deleteFramebuffer) void glDeleteFramebuffer(int f);
JS(bindFramebuffer) void glBindFramebuffer(int target, int f);
JS(framebufferTexture) void glFramebufferTexture(int att, int t);
JS(createRenderbuffer) int glCreateRenderbuffer();
JS(deleteRenderbuffer) void glDeleteRenderbuffer(int r);
JS(renderbufferStorage) void glRenderbufferStorage(int r, int samples, int fmt, int w, int h);
JS(framebufferRenderbuffer) void glFramebufferRenderbuffer(int att, int r);
JS(drawBuffers) void glDrawBuffers(int n);
JS(blitFramebuffer) void glBlit(int src, int dst, int w, int h);
JS(viewport) void glViewport(int w, int h);
JS(enable) void glEnable(int c);
JS(disable) void glDisable(int c);
JS(depthMask) void glDepthMask(int v);
JS(colorMask) void glColorMask(int v);
JS(blendFunc) void glBlendFunc(int s, int d);
JS(cullFace) void glCullFace(int m);
JS(polygonOffset) void glPolygonOffset(float a, float b);
JS(clear) void glClear(float r, float g, float b, float a, int mask);

enum {
  GL_TRIANGLES = 4, GL_BYTE = 0x1400, GL_SHORT = 0x1402, GL_FLOAT = 0x1406, GL_UNSIGNED_BYTE = 0x1401, GL_UNSIGNED_SHORT = 0x1403, GL_UNSIGNED_INT = 0x1405, GL_HALF_FLOAT = 0x140B,
  GL_ARRAY_BUFFER = 0x8892, GL_ELEMENT_ARRAY_BUFFER = 0x8893, GL_STATIC_DRAW = 0x88E4, GL_DYNAMIC_DRAW = 0x88E8,
  GL_VERTEX_SHADER = 0x8B31, GL_FRAGMENT_SHADER = 0x8B30, GL_TEXTURE_2D = 0x0DE1,
  GL_RGBA = 0x1908, GL_RGBA8 = 0x8058, GL_RGBA16F = 0x881A, GL_DEPTH_COMPONENT = 0x1902, GL_DEPTH_COMPONENT16 = 0x81A5, GL_DEPTH_COMPONENT24 = 0x81A6,
  GL_TEXTURE_MIN_FILTER = 0x2801, GL_TEXTURE_MAG_FILTER = 0x2800, GL_TEXTURE_WRAP_S = 0x2802, GL_TEXTURE_WRAP_T = 0x2803,
  GL_LINEAR = 0x2601, GL_NEAREST = 0x2600, GL_LINEAR_MIPMAP_LINEAR = 0x2703, GL_CLAMP_TO_EDGE = 0x812F, GL_REPEAT = 0x2901, GL_MIRRORED_REPEAT = 0x8370,
  GL_TEXTURE_COMPARE_MODE = 0x884C, GL_COMPARE_REF_TO_TEXTURE = 0x884E,
  GL_FRAMEBUFFER = 0x8D40, GL_COLOR_ATTACHMENT0 = 0x8CE0, GL_DEPTH_ATTACHMENT = 0x8D00, GL_RENDERBUFFER = 0x8D41,
  GL_DEPTH_TEST = 0x0B71, GL_BLEND = 0x0BE2, GL_CULL_FACE = 0x0B44, GL_POLYGON_OFFSET_FILL = 0x8037, GL_FRONT = 0x0404, GL_BACK = 0x0405,
  GL_ONE = 1, GL_ZERO = 0, GL_SRC_ALPHA = 0x0302, GL_ONE_MINUS_SRC_ALPHA = 0x0303,
  GL_COLOR_BUFFER_BIT = 0x4000, GL_DEPTH_BUFFER_BIT = 0x0100
};
