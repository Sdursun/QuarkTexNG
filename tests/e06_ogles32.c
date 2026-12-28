/*
 * e06_ogles32: the OpenGL ES 3.2 features of the ogles3 1.1 interface, as
 * extensions of an ES 3.1 context (docs/phase10-ogles3.md, "The ogles3 1.1
 * interface"): the extension list, border colours, blending, masks and
 * enables per draw buffer, glCopyImageSubData, texture buffers, ASTC,
 * geometry shaders and layered framebuffers, cube map arrays, stencil
 * textures, sample shading, multisample arrays, advanced blending,
 * framebuffer fetch, robustness, and the context tags.
 *
 * What depends on the host's OpenGL driver is skipped when the extension is
 * not listed. Built only when the ogles3 SDK is there (tests/Makefile).
 */
#include <proto/ogles3.h>
#include <GLES3/gl31.h>
#include <GLES2/gl2ext.h>
#include <proto/exec.h>
#include <proto/intuition.h>
#include <proto/dos.h>
#include <stdio.h>
#include <string.h>
#include "window.h"

static int failures;

static void check(const char *what, int ok) {
	if (!ok) ++failures;
	printf("e06: %s %s\n", ok ? "PASS" : "FAIL", what);
	fflush(stdout);
}

static void checkInt(const char *what, GLint value, GLint expected) {
	if (value != expected) ++failures;
	printf("e06: %s %s: %ld, expected %ld\n", value == expected ? "PASS" : "FAIL", what, (long) value, (long) expected);
	fflush(stdout);
}

static void noError(const char *what) {
	GLenum e = glGetError();
	if (e != GL_NO_ERROR) {
		++failures;
		printf("e06: FAIL %s: GL error 0x%04lx\n", what, (unsigned long) e);
		fflush(stdout);
		while (glGetError() != GL_NO_ERROR) {}
	}
}

static void expectAt(const char *what, int x, int y, int r, int g, int b) {
	GLubyte p[4] = {0, 0, 0, 0};
	int ok;
	glReadPixels(x, y, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, p);
	ok = p[0] >= r - 6 && p[0] <= r + 6 && p[1] >= g - 6 && p[1] <= g + 6 && p[2] >= b - 6 && p[2] <= b + 6;
	if (!ok) ++failures;
	printf("e06: %s %s: (%d, %d, %d), expected (%d, %d, %d)\n", ok ? "PASS" : "FAIL", what, p[0], p[1], p[2], r, g, b);
	fflush(stdout);
}

static GLuint shader(GLenum type, const char *source) {
	GLuint s = glCreateShader(type);
	GLint ok = 0;
	glShaderSource(s, 1, &source, NULL);
	glCompileShader(s);
	glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
	if (!ok) {
		char log[512];
		log[0] = 0;
		glGetShaderInfoLog(s, sizeof(log), NULL, log);
		printf("e06: shader log: %s\n", log);
	}
	return s;
}

static GLuint link3(const char *what, const char *vertex, const char *geometry, const char *fragment) {
	GLuint p = glCreateProgram();
	GLint ok = 0;
	glAttachShader(p, shader(GL_VERTEX_SHADER, vertex));
	if (geometry) glAttachShader(p, shader(GL_GEOMETRY_SHADER_EXT, geometry));
	glAttachShader(p, shader(GL_FRAGMENT_SHADER, fragment));
	glLinkProgram(p);
	glGetProgramiv(p, GL_LINK_STATUS, &ok);
	check(what, ok);
	if (!ok) {
		char log[512];
		log[0] = 0;
		glGetProgramInfoLog(p, sizeof(log), NULL, log);
		printf("e06: program log: %s\n", log);
	}
	glUseProgram(p);
	return p;
}

/* Whether name is in GL_EXTENSIONS, as a whole word. */
static int listed(const char *name) {
	const char *all = (const char *) glGetString(GL_EXTENSIONS);
	size_t n = strlen(name);
	while (all && (all = strstr(all, name))) {
		if (all[n] == ' ' || all[n] == 0) return 1;
		all += n;
	}
	return 0;
}

static int has(const char *name) {
	if (listed(name)) return 1;
	printf("e06: SKIP %s: not listed\n", name);
	return 0;
}

static void nearest(GLenum target) {
	glTexParameteri(target, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(target, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
}

/* An RGBA8 texture of one colour, w x h, immutable. */
static GLuint plain(int w, int h, GLuint rgba) {
	static GLuint texels[64];
	GLuint t;
	int i;
	for (i = 0; i < w * h; ++i) texels[i] = rgba;
	glGenTextures(1, &t);
	glBindTexture(GL_TEXTURE_2D, t);
	glTexStorage2D(GL_TEXTURE_2D, 1, GL_RGBA8, w, h);
	glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, texels);
	nearest(GL_TEXTURE_2D);
	return t;
}

/* An ASTC block of one colour (a void extent, LDR). */
static void astcBlock(GLubyte *b, int r, int g, int b_) {
	memset(b, 0xFF, 16);
	b[0] = 0xFC;
	b[1] = 0xFD;
	b[8] = b[9] = (GLubyte) r;
	b[10] = b[11] = (GLubyte) g;
	b[12] = b[13] = (GLubyte) b_;
}

#define MIDDLE WIDTH / 2, HEIGHT / 2

static void drawQuad(void) { glDrawArrays(GL_TRIANGLE_STRIP, 0, 4); }

static const char *quadVertex =
	"#version 310 es\n"
	"layout(location = 0) in vec2 pos;\n"
	"out vec2 uv;\n"
	"void main() { uv = pos * 0.5 + 0.5; gl_Position = vec4(pos, 0.0, 1.0); }\n";
static const char *texFragment =
	"#version 310 es\n"
	"precision mediump float;\n"
	"uniform sampler2D t;\n"
	"uniform vec2 off;\n"
	"in vec2 uv;\n"
	"layout(location = 0) out vec4 o;\n"
	"void main() { o = texture(t, uv + off); }\n";
static const char *colourFragment =
	"#version 310 es\n"
	"precision mediump float;\n"
	"uniform vec4 colour;\n"
	"layout(location = 0) out vec4 o;\n"
	"void main() { o = colour; }\n";

static void testExtensions(void) {
	static const char *const expected[] = {"GL_EXT_blend_minmax", "GL_EXT_robustness", "GL_KHR_robustness",
		"GL_KHR_texture_compression_astc_ldr", "GL_EXT_texture_border_clamp", "GL_OES_texture_border_clamp",
		"GL_EXT_draw_buffers_indexed", "GL_OES_draw_buffers_indexed", "GL_EXT_copy_image", "GL_OES_copy_image",
		"GL_OES_sample_shading", "GL_OES_sample_variables", "GL_EXT_texture_cube_map_array",
		"GL_EXT_texture_buffer", "GL_OES_texture_buffer", "GL_OES_texture_storage_multisample_2d_array",
		"GL_EXT_geometry_shader", "GL_OES_geometry_shader", "GL_EXT_shader_io_blocks", "GL_OES_shader_image_atomic"};
	GLint n = 0, i, same = 1, words = 0;
	const char *all = (const char *) glGetString(GL_EXTENSIONS);
	unsigned k;
	for (k = 0; k < sizeof(expected) / sizeof(expected[0]); ++k)
		if (!listed(expected[k])) {
			++failures;
			printf("e06: FAIL not listed: %s\n", expected[k]);
		}
	glGetIntegerv(GL_NUM_EXTENSIONS, &n);
	for (i = 0; i < n; ++i) {
		const char *one = (const char *) glGetStringi(GL_EXTENSIONS, i);
		if (!one || !listed(one)) same = 0;
	}
	for (; *all; ++words) {
		while (*all == ' ') ++all;
		if (!*all) break;
		while (*all && *all != ' ') ++all;
	}
	check("glGetStringi's names are all in GL_EXTENSIONS", same);
	checkInt("GL_NUM_EXTENSIONS counts GL_EXTENSIONS", n, words);
	check("the same string at the next call", glGetString(GL_EXTENSIONS) == glGetString(GL_EXTENSIONS));
	noError("extensions");
}

static void testBorder(GLuint pTex) {
	static const GLfloat orange[4] = {1.0f, 0.5f, 0.0f, 1.0f};
	static const GLfloat blue[4] = {0.0f, 0.0f, 1.0f, 1.0f};
	static const GLuint words[4] = {7, 0xFFFFFFF0UL, 3, 1};
	GLfloat f[4] = {0, 0, 0, 0};
	GLuint u[4] = {0, 0, 0, 0};
	GLuint t = plain(4, 4, 0x00FF00FFUL), s, ti;
	glUseProgram(pTex);
	glUniform2f(glGetUniformLocation(pTex, "off"), 1.0f, 0.0f);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER_EXT);
	glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR_EXT, orange);
	drawQuad();
	expectAt("a texture's border colour", MIDDLE, 255, 128, 0);
	glGetTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR_EXT, f);
	check("glGetTexParameterfv: border colour", f[0] == 1.0f && f[1] == 0.5f && f[2] == 0.0f && f[3] == 1.0f);
	glGenSamplers(1, &s);
	glSamplerParameteri(s, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glSamplerParameteri(s, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glSamplerParameteri(s, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER_EXT);
	glSamplerParameterfv(s, GL_TEXTURE_BORDER_COLOR_EXT, blue);
	glBindSampler(0, s);
	drawQuad();
	expectAt("a sampler's border colour", MIDDLE, 0, 0, 255);
	memset(f, 0, sizeof(f));
	glGetSamplerParameterfv(s, GL_TEXTURE_BORDER_COLOR_EXT, f);
	check("glGetSamplerParameterfv: border colour", f[0] == 0.0f && f[2] == 1.0f && f[3] == 1.0f);
	glBindSampler(0, 0);
	glDeleteSamplers(1, &s);
	glGenTextures(1, &ti);
	glBindTexture(GL_TEXTURE_2D, ti);
	glTexStorage2D(GL_TEXTURE_2D, 1, GL_RGBA32UI, 1, 1);
	glTexParameterIuivEXT(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR_EXT, words);
	glGetTexParameterIuivEXT(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR_EXT, u);
	check("glTexParameterIuivEXT and back", u[0] == 7 && u[1] == 0xFFFFFFF0UL && u[2] == 3 && u[3] == 1);
	noError("border colours");
	glUniform2f(glGetUniformLocation(pTex, "off"), 0.0f, 0.0f);
	glDeleteTextures(1, &ti);
	glDeleteTextures(1, &t);
}

static void testDrawBuffers(void) {
	static const char *two =
		"#version 310 es\n"
		"precision mediump float;\n"
		"layout(location = 0) out vec4 a;\n"
		"layout(location = 1) out vec4 b;\n"
		"void main() { a = vec4(1.0, 0.5, 0.0, 1.0); b = vec4(1.0, 0.5, 1.0, 1.0); }\n";
	static const GLenum both[2] = {GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1};
	static const GLfloat grey[4] = {0.0f, 0.25f, 0.0f, 1.0f};
	GLuint t[2], fbo, p = link3("a program with two outputs", quadVertex, NULL, two);
	GLint v = 0;
	GLboolean m[4] = {1, 1, 1, 1};
	t[0] = plain(4, 4, 0);
	t[1] = plain(4, 4, 0);
	glGenFramebuffers(1, &fbo);
	glBindFramebuffer(GL_FRAMEBUFFER, fbo);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t[0], 0);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, GL_TEXTURE_2D, t[1], 0);
	glDrawBuffers(2, both);
	glViewport(0, 0, 4, 4);
	glClearBufferfv(GL_COLOR, 0, grey);
	glClearBufferfv(GL_COLOR, 1, grey);
	glEnableiEXT(GL_BLEND, 0);
	glDisableiEXT(GL_BLEND, 1);
	glBlendEquationiEXT(0, GL_FUNC_ADD);
	glBlendFunciEXT(0, GL_ONE, GL_ONE);
	glColorMaskiEXT(1, GL_TRUE, GL_FALSE, GL_TRUE, GL_TRUE);
	check("glIsEnablediEXT per buffer", glIsEnablediEXT(GL_BLEND, 0) && !glIsEnablediEXT(GL_BLEND, 1));
	glGetIntegeri_v(GL_BLEND_DST_RGB, 0, &v);
	checkInt("glGetIntegeri_v GL_BLEND_DST_RGB of buffer 0", v, GL_ONE);
	glGetBooleani_v(GL_COLOR_WRITEMASK, 1, m);
	check("glGetBooleani_v GL_COLOR_WRITEMASK of buffer 1", m[0] && !m[1] && m[2] && m[3]);
	drawQuad();
	glReadBuffer(GL_COLOR_ATTACHMENT0);
	expectAt("buffer 0 blended", 1, 1, 255, 191, 0);
	glReadBuffer(GL_COLOR_ATTACHMENT1);
	expectAt("buffer 1 not blended, green masked", 1, 1, 255, 64, 255);
	glDisable(GL_BLEND);
	glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
	glBlendFunc(GL_ONE, GL_ZERO);
	noError("draw buffers");
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	glViewport(0, 0, WIDTH, HEIGHT);
	glDeleteFramebuffers(1, &fbo);
	glDeleteTextures(2, t);
	glDeleteProgram(p);
}

static void testCopyImage(GLuint pTex) {
	GLuint a = plain(4, 4, 0xFF0000FFUL), b = plain(4, 4, 0x0000FFFFUL), i;
	static const GLuint value = 0x11223344UL;
	GLubyte p[4] = {0, 0, 0, 0};
	GLuint fbo;
	/* The red texture's left half over the blue one's right half. */
	glCopyImageSubDataEXT(a, GL_TEXTURE_2D, 0, 0, 0, 0, b, GL_TEXTURE_2D, 0, 2, 0, 0, 2, 4, 1);
	noError("glCopyImageSubDataEXT");
	glUseProgram(pTex);
	glBindTexture(GL_TEXTURE_2D, b);
	drawQuad();
	expectAt("glCopyImageSubDataEXT: copied half", 3 * WIDTH / 4, HEIGHT / 2, 255, 0, 0);
	expectAt("glCopyImageSubDataEXT: the other half", WIDTH / 4, HEIGHT / 2, 0, 0, 255);
	/* Bits move as they are between formats of one size. */
	glGenTextures(1, &i);
	glBindTexture(GL_TEXTURE_2D, i);
	glTexStorage2D(GL_TEXTURE_2D, 1, GL_R32UI, 1, 1);
	glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 1, 1, GL_RED_INTEGER, GL_UNSIGNED_INT, &value);
	glCopyImageSubDataOES(i, GL_TEXTURE_2D, 0, 0, 0, 0, b, GL_TEXTURE_2D, 0, 0, 0, 0, 1, 1, 1);
	noError("glCopyImageSubDataOES between formats");
	glGenFramebuffers(1, &fbo);
	glBindFramebuffer(GL_FRAMEBUFFER, fbo);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, b, 0);
	glReadPixels(0, 0, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, p);
	check("R32UI to RGBA8: the low byte is red", p[0] == 0x44 && p[1] == 0x33 && p[2] == 0x22 && p[3] == 0x11);
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	glDeleteFramebuffers(1, &fbo);
	glCopyImageSubDataEXT(a, GL_TEXTURE_2D, 0, 3, 0, 0, b, GL_TEXTURE_2D, 0, 0, 0, 0, 4, 4, 1);
	checkInt("outside the image: GL_INVALID_VALUE", (GLint) glGetError(), GL_INVALID_VALUE);
	glDeleteTextures(1, &i);
	glDeleteTextures(1, &a);
	glDeleteTextures(1, &b);
}

static void testTextureBuffer(void) {
	static const char *floats =
		"#version 310 es\n"
		"#extension GL_EXT_texture_buffer : require\n"
		"precision highp float;\n"
		"uniform highp samplerBuffer t;\n"
		"uniform int at;\n"
		"layout(location = 0) out vec4 o;\n"
		"void main() { o = vec4(texelFetch(t, at).rgb, float(textureSize(t)) / 255.0); }\n";
	static const char *writer =
		"#version 310 es\n"
		"#extension GL_EXT_texture_buffer : require\n"
		"layout(local_size_x = 4) in;\n"
		"layout(r32ui, binding = 0) writeonly uniform highp uimageBuffer img;\n"
		"void main() { imageStore(img, int(gl_LocalInvocationID.x), uvec4(1000u + gl_LocalInvocationID.x)); }\n";
	static const GLfloat rgba[2][4] = {{1.0f, 0.0f, 0.0f, 1.0f}, {0.0f, 0.5f, 1.0f, 1.0f}};
	static const GLushort halves[4] = {0x0000, 0x3C00, 0x3800, 0x3C00}; /* 0, 1, 0.5, 1 */
	static const GLubyte bytes[8] = {255, 255, 0, 255, 0, 255, 255, 255};
	GLuint buf, t, p = link3("a samplerBuffer program", quadVertex, NULL, floats), pc, cs;
	GLint at = glGetUniformLocation(p, "at"), v = 0, align = 0, ok = 0;
	const GLuint *map;
	GLfloat green[4] = {0.0f, 1.0f, 0.0f, 1.0f};
	glGetIntegerv(GL_MAX_TEXTURE_BUFFER_SIZE_EXT, &v);
	check("GL_MAX_TEXTURE_BUFFER_SIZE at least 65536", v >= 65536);
	glGetIntegerv(GL_TEXTURE_BUFFER_OFFSET_ALIGNMENT_EXT, &align);
	check("GL_TEXTURE_BUFFER_OFFSET_ALIGNMENT is 1 to 256", align >= 1 && align <= 256);
	glGenBuffers(1, &buf);
	glBindBuffer(GL_TEXTURE_BUFFER_EXT, buf);
	glGetIntegerv(GL_TEXTURE_BUFFER_BINDING_EXT, &v);
	checkInt("GL_TEXTURE_BUFFER_BINDING", v, (GLint) buf);
	glBufferData(GL_TEXTURE_BUFFER_EXT, 1024, NULL, GL_DYNAMIC_DRAW);
	glBufferSubData(GL_TEXTURE_BUFFER_EXT, 0, sizeof(rgba), rgba);
	glGenTextures(1, &t);
	glBindTexture(GL_TEXTURE_BUFFER_EXT, t);
	glTexBufferEXT(GL_TEXTURE_BUFFER_EXT, GL_RGBA32F, buf);
	noError("glTexBufferEXT");
	glUniform1i(at, 1);
	drawQuad();
	expectAt("RGBA32F texel 1", MIDDLE, 0, 128, 255);
	glBufferSubData(GL_TEXTURE_BUFFER_EXT, 16, sizeof(green), green);
	drawQuad();
	expectAt("RGBA32F after glBufferSubData", MIDDLE, 0, 255, 0);
	glTexBufferEXT(GL_TEXTURE_BUFFER_EXT, GL_RGBA16F, buf);
	glBufferSubData(GL_TEXTURE_BUFFER_EXT, 0, sizeof(halves), halves);
	glUniform1i(at, 0);
	drawQuad();
	expectAt("RGBA16F texel 0", MIDDLE, 0, 255, 128);
	glBufferSubData(GL_TEXTURE_BUFFER_EXT, 256, sizeof(bytes), bytes);
	glTexBufferRangeEXT(GL_TEXTURE_BUFFER_EXT, GL_RGBA8, buf, 256, 8);
	noError("glTexBufferRangeEXT");
	drawQuad();
	expectAt("RGBA8 range, texel 0", MIDDLE, 255, 255, 0);
	glUniform1i(at, 1);
	drawQuad();
	expectAt("RGBA8 range, texel 1", MIDDLE, 0, 255, 255);
	glGetTexLevelParameteriv(GL_TEXTURE_BUFFER_EXT, 0, GL_TEXTURE_BUFFER_OFFSET_EXT, &v);
	checkInt("GL_TEXTURE_BUFFER_OFFSET", v, 256);
	glGetTexLevelParameteriv(GL_TEXTURE_BUFFER_EXT, 0, GL_TEXTURE_BUFFER_SIZE_EXT, &v);
	checkInt("GL_TEXTURE_BUFFER_SIZE", v, 8);
	glGetTexLevelParameteriv(GL_TEXTURE_BUFFER_EXT, 0, GL_TEXTURE_BUFFER_DATA_STORE_BINDING_EXT, &v);
	checkInt("GL_TEXTURE_BUFFER_DATA_STORE_BINDING", v, (GLint) buf);

	/* A compute shader writes the buffer through an image. */
	pc = glCreateProgram();
	glAttachShader(pc, cs = shader(GL_COMPUTE_SHADER, writer));
	glLinkProgram(pc);
	glGetProgramiv(pc, GL_LINK_STATUS, &ok);
	check("a uimageBuffer program", ok);
	glTexBufferEXT(GL_TEXTURE_BUFFER_EXT, GL_R32UI, buf);
	glUseProgram(pc);
	glBindImageTexture(0, t, 0, GL_FALSE, 0, GL_WRITE_ONLY, GL_R32UI);
	glDispatchCompute(1, 1, 1);
	glMemoryBarrier(GL_BUFFER_UPDATE_BARRIER_BIT | GL_CLIENT_MAPPED_BUFFER_BARRIER_BIT_EXT);
	map = (const GLuint *) glMapBufferRange(GL_TEXTURE_BUFFER_EXT, 0, 16, GL_MAP_READ_BIT);
	check("an image's writes read back from the buffer", map && map[0] == 1000 && map[1] == 1001 && map[2] == 1002 && map[3] == 1003);
	if (map) glUnmapBuffer(GL_TEXTURE_BUFFER_EXT);
	noError("texture buffers");
	glBindImageTexture(0, 0, 0, GL_FALSE, 0, GL_READ_ONLY, GL_R32UI);
	glDeleteTextures(1, &t);
	glDeleteBuffers(1, &buf);
	glDeleteShader(cs);
	glDeleteProgram(pc);
	glDeleteProgram(p);
}

static void testAstc(GLuint pTex) {
	GLubyte blocks[4 * 16];
	GLuint t;
	glUseProgram(pTex);
	glGenTextures(1, &t);
	glBindTexture(GL_TEXTURE_2D, t);
	nearest(GL_TEXTURE_2D);
	astcBlock(blocks, 255, 128, 0);
	glCompressedTexImage2D(GL_TEXTURE_2D, 0, GL_COMPRESSED_RGBA_ASTC_4x4_KHR, 4, 4, 0, 16, blocks);
	noError("glCompressedTexImage2D ASTC");
	drawQuad();
	expectAt("an ASTC 4x4 block", MIDDLE, 255, 128, 0);
	glCompressedTexImage2D(GL_TEXTURE_2D, 0, GL_COMPRESSED_SRGB8_ALPHA8_ASTC_4x4_KHR, 4, 4, 0, 16, blocks);
	drawQuad();
	expectAt("the same as sRGB", MIDDLE, 255, 55, 0);
	glCompressedTexImage2D(GL_TEXTURE_2D, 0, GL_COMPRESSED_RGBA_ASTC_4x4_KHR, 5, 4, 0, 16, blocks);
	checkInt("a wrong size: GL_INVALID_VALUE", (GLint) glGetError(), GL_INVALID_VALUE);
	glDeleteTextures(1, &t);
	/* 8x8 blocks, 16 x 16 texels, immutable; then one block replaced. */
	glGenTextures(1, &t);
	glBindTexture(GL_TEXTURE_2D, t);
	nearest(GL_TEXTURE_2D);
	glTexStorage2D(GL_TEXTURE_2D, 1, 0x93B7, 16, 16); /* GL_COMPRESSED_RGBA_ASTC_8x8_KHR */
	astcBlock(blocks, 255, 0, 0);
	astcBlock(blocks + 16, 0, 255, 0);
	astcBlock(blocks + 32, 0, 0, 255);
	astcBlock(blocks + 48, 255, 255, 255);
	glCompressedTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 16, 16, 0x93B7, 64, blocks);
	noError("glTexStorage2D and glCompressedTexSubImage2D ASTC 8x8");
	drawQuad();
	expectAt("ASTC 8x8, block 0", WIDTH / 4, HEIGHT / 4, 255, 0, 0);
	expectAt("ASTC 8x8, block 1", 3 * WIDTH / 4, HEIGHT / 4, 0, 255, 0);
	expectAt("ASTC 8x8, block 2", WIDTH / 4, 3 * HEIGHT / 4, 0, 0, 255);
	astcBlock(blocks, 255, 255, 0);
	glCompressedTexSubImage2D(GL_TEXTURE_2D, 0, 8, 8, 8, 8, 0x93B7, 16, blocks);
	drawQuad();
	expectAt("ASTC 8x8, block 3 replaced", 3 * WIDTH / 4, 3 * HEIGHT / 4, 255, 255, 0);
	noError("ASTC");
	glDeleteTextures(1, &t);
}

static void testGeometry(void) {
	static const char *vertex =
		"#version 310 es\n"
		"#extension GL_EXT_shader_io_blocks : require\n"
		"layout(location = 0) in vec2 pos;\n"
		"out Link { vec4 c; } link;\n"
		"void main() { link.c = vec4(0.0, 1.0, 1.0, 1.0); gl_Position = vec4(pos, 0.0, 1.0); }\n";
	/* One point in, a square of the right half out. */
	static const char *geometry =
		"#version 310 es\n"
		"#extension GL_EXT_geometry_shader : require\n"
		"#extension GL_EXT_shader_io_blocks : require\n"
		"layout(points) in;\n"
		"layout(triangle_strip, max_vertices = 4) out;\n"
		"in Link { vec4 c; } link[];\n"
		"out vec4 c;\n"
		"void main() {\n"
		"	for (int i = 0; i < 4; ++i) {\n"
		"		c = link[0].c;\n"
		"		gl_Position = vec4(float(i & 1), float(i >> 1) * 2.0 - 1.0, 0.0, 1.0);\n"
		"		EmitVertex();\n"
		"	}\n"
		"	EndPrimitive();\n"
		"}\n";
	static const char *fragment =
		"#version 310 es\n"
		"precision mediump float;\n"
		"in vec4 c;\n"
		"layout(location = 0) out vec4 o;\n"
		"void main() { o = c; }\n";
	/* A triangle in, one a layer out, each layer its own colour. */
	static const char *layers =
		"#version 310 es\n"
		"#extension GL_EXT_geometry_shader : require\n"
		"layout(triangles) in;\n"
		"layout(triangle_strip, max_vertices = 6) out;\n"
		"out vec4 c;\n"
		"void main() {\n"
		"	for (int l = 0; l < 2; ++l) {\n"
		"		for (int i = 0; i < 3; ++i) {\n"
		"			gl_Layer = l;\n"
		"			c = l == 0 ? vec4(1.0, 0.0, 0.0, 1.0) : vec4(0.0, 0.0, 1.0, 1.0);\n"
		"			gl_Position = gl_in[i].gl_Position;\n"
		"			EmitVertex();\n"
		"		}\n"
		"		EndPrimitive();\n"
		"	}\n"
		"}\n";
	GLuint p = link3("a geometry shader program", vertex, geometry, fragment), t, fbo;
	GLint v = 0;
	glGetProgramiv(p, GL_GEOMETRY_LINKED_VERTICES_OUT_EXT, &v);
	checkInt("GL_GEOMETRY_LINKED_VERTICES_OUT", v, 4);
	glGetProgramiv(p, GL_GEOMETRY_LINKED_INPUT_TYPE_EXT, &v);
	checkInt("GL_GEOMETRY_LINKED_INPUT_TYPE", v, GL_POINTS);
	glClearColor(0, 0, 0, 1);
	glClear(GL_COLOR_BUFFER_BIT);
	glDrawArrays(GL_POINTS, 0, 1);
	expectAt("the square made of a point", 3 * WIDTH / 4, HEIGHT / 2, 0, 255, 255);
	expectAt("beside it", WIDTH / 4, HEIGHT / 2, 0, 0, 0);
	noError("geometry shader");
	glDeleteProgram(p);

	p = link3("a layered program", quadVertex, layers, fragment);
	glGenTextures(1, &t);
	glBindTexture(GL_TEXTURE_2D_ARRAY, t);
	glTexStorage3D(GL_TEXTURE_2D_ARRAY, 1, GL_RGBA8, 4, 4, 2);
	glGenFramebuffers(1, &fbo);
	glBindFramebuffer(GL_FRAMEBUFFER, fbo);
	glFramebufferTextureEXT(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, t, 0);
	checkInt("glFramebufferTextureEXT: complete", (GLint) glCheckFramebufferStatus(GL_FRAMEBUFFER), GL_FRAMEBUFFER_COMPLETE);
	glGetFramebufferAttachmentParameteriv(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_FRAMEBUFFER_ATTACHMENT_LAYERED_EXT, &v);
	checkInt("GL_FRAMEBUFFER_ATTACHMENT_LAYERED", v, GL_TRUE);
	glViewport(0, 0, 4, 4);
	drawQuad();
	glFramebufferTextureLayer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, t, 0, 0);
	expectAt("layer 0", 1, 1, 255, 0, 0);
	glFramebufferTextureLayer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, t, 0, 1);
	expectAt("layer 1", 1, 1, 0, 0, 255);
	noError("layered framebuffer");
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	glViewport(0, 0, WIDTH, HEIGHT);
	glDeleteFramebuffers(1, &fbo);
	glDeleteTextures(1, &t);
	glDeleteProgram(p);
}

static void testCubeArray(void) {
	static const char *fragment =
		"#version 310 es\n"
		"#extension GL_EXT_texture_cube_map_array : require\n"
		"precision mediump float;\n"
		"uniform mediump samplerCubeArray t;\n"
		"layout(location = 0) out vec4 o;\n"
		"void main() { o = texture(t, vec4(-1.0, 0.0, 0.0, 1.0)); }\n";
	static GLuint faces[12];
	GLuint t, p = link3("a samplerCubeArray program", quadVertex, NULL, fragment);
	int i;
	for (i = 0; i < 12; ++i) faces[i] = 0x000000FFUL;
	faces[7] = 0xFF00FFFFUL; /* cube 1, face -X */
	glGenTextures(1, &t);
	glBindTexture(GL_TEXTURE_CUBE_MAP_ARRAY_EXT, t);
	nearest(GL_TEXTURE_CUBE_MAP_ARRAY_EXT);
	glTexStorage3D(GL_TEXTURE_CUBE_MAP_ARRAY_EXT, 1, GL_RGBA8, 1, 1, 12);
	glTexSubImage3D(GL_TEXTURE_CUBE_MAP_ARRAY_EXT, 0, 0, 0, 0, 1, 1, 12, GL_RGBA, GL_UNSIGNED_BYTE, faces);
	noError("a cube map array");
	drawQuad();
	expectAt("cube 1, face -X", MIDDLE, 255, 0, 255);
	glDeleteTextures(1, &t);
	glDeleteProgram(p);
}

static void testStencil(void) {
	static const char *fragment =
		"#version 310 es\n"
		"precision mediump float;\n"
		"uniform mediump usampler2D t;\n"
		"layout(location = 0) out vec4 o;\n"
		"void main() { uint s = texelFetch(t, ivec2(1, 0), 0).r; o = s == 200u ? vec4(0.0, 1.0, 0.0, 1.0) : vec4(1.0, 0.0, 0.0, 1.0); }\n";
	static const GLubyte values[4] = {1, 200, 3, 4};
	GLuint t, p;
	if (!has("GL_OES_texture_stencil8")) return;
	p = link3("a stencil texture program", quadVertex, NULL, fragment);
	glGenTextures(1, &t);
	glBindTexture(GL_TEXTURE_2D, t);
	nearest(GL_TEXTURE_2D);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_STENCIL_INDEX8, 2, 2, 0, GL_STENCIL_INDEX_OES, GL_UNSIGNED_BYTE, values);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
	noError("a GL_STENCIL_INDEX8 texture");
	drawQuad();
	expectAt("the stencil value 200", MIDDLE, 0, 255, 0);
	glDeleteTextures(1, &t);
	glDeleteProgram(p);
}

static void testSamples(void) {
	static const char *samples =
		"#version 310 es\n"
		"#extension GL_OES_sample_variables : require\n"
		"precision mediump float;\n"
		"layout(location = 0) out vec4 o;\n"
		"void main() { o = vec4(gl_SampleID == 0 ? 1.0 : 0.0, 0.0, 1.0, 1.0); }\n";
	static const char *fetch =
		"#version 310 es\n"
		"#extension GL_OES_texture_storage_multisample_2d_array : require\n"
		"precision mediump float;\n"
		"uniform mediump sampler2DMSArray t;\n"
		"layout(location = 0) out vec4 o;\n"
		"void main() { o = vec4(texelFetch(t, ivec3(0, 0, 1), 0).r, texelFetch(t, ivec3(0, 0, 1), 1).r, 1.0, 1.0); }\n";
	GLuint t, fbo, p = link3("a gl_SampleID program", quadVertex, NULL, samples), p2;
	GLfloat f = 0;
	glGenTextures(1, &t);
	glBindTexture(GL_TEXTURE_2D_MULTISAMPLE_ARRAY_OES, t);
	glTexStorage3DMultisampleOES(GL_TEXTURE_2D_MULTISAMPLE_ARRAY_OES, 4, GL_RGBA8, 4, 4, 2, GL_TRUE);
	noError("glTexStorage3DMultisampleOES");
	glGenFramebuffers(1, &fbo);
	glBindFramebuffer(GL_FRAMEBUFFER, fbo);
	glFramebufferTextureLayer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, t, 0, 1);
	checkInt("a multisample layer: complete", (GLint) glCheckFramebufferStatus(GL_FRAMEBUFFER), GL_FRAMEBUFFER_COMPLETE);
	glEnable(GL_SAMPLE_SHADING_OES);
	glMinSampleShadingOES(1.0f);
	glGetFloatv(GL_MIN_SAMPLE_SHADING_VALUE_OES, &f);
	check("GL_SAMPLE_SHADING and its value", glIsEnabled(GL_SAMPLE_SHADING_OES) && f == 1.0f);
	glViewport(0, 0, 4, 4);
	drawQuad();
	glDisable(GL_SAMPLE_SHADING_OES);
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	glViewport(0, 0, WIDTH, HEIGHT);
	p2 = link3("a sampler2DMSArray program", quadVertex, NULL, fetch);
	drawQuad();
	expectAt("sample 0 is red, sample 1 is not", MIDDLE, 255, 0, 255);
	noError("samples");
	glDeleteFramebuffers(1, &fbo);
	glDeleteTextures(1, &t);
	glDeleteProgram(p);
	glDeleteProgram(p2);
}

static void testAdvancedBlend(void) {
	static const char *fragment =
		"#version 310 es\n"
		"#extension GL_KHR_blend_equation_advanced : require\n"
		"precision mediump float;\n"
		"uniform vec4 colour;\n"
		"layout(blend_support_all_equations) out;\n"
		"layout(location = 0) out vec4 o;\n"
		"void main() { o = colour; }\n";
	GLuint p;
	if (!has("GL_KHR_blend_equation_advanced")) return;
	p = link3("a blend_support_all_equations program", quadVertex, NULL, fragment);
	glUniform4f(glGetUniformLocation(p, "colour"), 0.5f, 1.0f, 0.25f, 1.0f);
	glClearColor(0.5f, 0.5f, 1.0f, 1.0f);
	glClear(GL_COLOR_BUFFER_BIT);
	glEnable(GL_BLEND);
	glBlendEquation(GL_MULTIPLY_KHR);
	glBlendBarrierKHR();
	drawQuad();
	expectAt("GL_MULTIPLY_KHR", MIDDLE, 64, 128, 64);
	glClear(GL_COLOR_BUFFER_BIT);
	glBlendEquation(GL_DIFFERENCE_KHR);
	glBlendBarrierKHR();
	drawQuad();
	expectAt("GL_DIFFERENCE_KHR", MIDDLE, 0, 128, 191);
	glBlendEquation(GL_FUNC_ADD);
	glDisable(GL_BLEND);
	noError("advanced blending");
	glDeleteProgram(p);
}

static void testFetch(void) {
	static const char *fragment =
		"#version 310 es\n"
		"#extension GL_EXT_shader_framebuffer_fetch : require\n"
		"precision mediump float;\n"
		"layout(location = 0) inout vec4 o;\n"
		"void main() { o = vec4(o.b, o.r, o.g, 1.0); }\n";
	GLuint p;
	if (!has("GL_EXT_shader_framebuffer_fetch")) return;
	p = link3("a framebuffer fetch program", quadVertex, NULL, fragment);
	glClearColor(1.0f, 0.5f, 0.0f, 1.0f);
	glClear(GL_COLOR_BUFFER_BIT);
	drawQuad();
	expectAt("the colours turned round", MIDDLE, 0, 255, 128);
	noError("framebuffer fetch");
	glDeleteProgram(p);
}

static void testRobust(GLuint pColour) {
	GLubyte pixels[16 + 4];
	GLfloat f[5] = {-1, -1, -1, -1, -1};
	GLint at = glGetUniformLocation(pColour, "colour"), v = -1;
	memset(pixels, 0xAA, sizeof(pixels));
	glClearColor(0, 1, 0, 1);
	glClear(GL_COLOR_BUFFER_BIT);
	glReadnPixelsKHR(0, 0, 2, 2, GL_RGBA, GL_UNSIGNED_BYTE, 15, pixels);
	checkInt("glReadnPixelsKHR, a byte short: GL_INVALID_OPERATION", (GLint) glGetError(), GL_INVALID_OPERATION);
	check("nothing written", pixels[0] == 0xAA && pixels[15] == 0xAA);
	glReadnPixelsEXT(0, 0, 2, 2, GL_RGBA, GL_UNSIGNED_BYTE, 16, pixels);
	check("glReadnPixelsEXT that fits", pixels[0] == 0 && pixels[1] == 255 && pixels[13] == 255 && pixels[16] == 0xAA);
	glUseProgram(pColour);
	glUniform4f(at, 1.0f, 2.0f, 3.0f, 4.0f);
	glGetnUniformfvKHR(pColour, at, 12, f);
	checkInt("glGetnUniformfvKHR, a value short: GL_INVALID_OPERATION", (GLint) glGetError(), GL_INVALID_OPERATION);
	check("no value written", f[0] == -1.0f);
	glGetnUniformfvEXT(pColour, at, 16, f);
	check("glGetnUniformfvEXT that fits", f[0] == 1.0f && f[3] == 4.0f && f[4] == -1.0f);
	checkInt("glGetGraphicsResetStatusKHR", (GLint) glGetGraphicsResetStatusKHR(), GL_NO_ERROR);
	glGetIntegerv(GL_RESET_NOTIFICATION_STRATEGY_EXT, &v);
	checkInt("GL_RESET_NOTIFICATION_STRATEGY", v, GL_NO_RESET_NOTIFICATION_EXT);
	noError("robustness");
}

static void testTags(struct Window *win) {
	ULONG err = 0;
	void *c = aglCreateContextTags2(&err, OGLES3_CCT_WINDOW, (ULONG) win, OGLES3_CCT_PISTORM_ES_VERSION, 31,
		OGLES3_CCT_PISTORM_SWAP_BEHAVIOR, 99, TAG_DONE);
	check("a bad SWAP_BEHAVIOR gives no context and an error", !c && err);
	if (c) aglDestroyContext(c);
	c = aglCreateContextTags2(&err, OGLES3_CCT_WINDOW, (ULONG) win, OGLES3_CCT_PISTORM_ES_VERSION, 31,
		OGLES3_CCT_PISTORM_SWAP_BEHAVIOR, OGLES3_SWAP_DESTROYED, OGLES3_CCT_PISTORM_BUFFERS, 3, TAG_DONE);
	check("SWAP_DESTROYED and three buffers", c != NULL);
	if (c) aglDestroyContext(c);
	c = aglCreateContextTags2(&err, OGLES3_CCT_WINDOW, (ULONG) win, OGLES3_CCT_PISTORM_ES_VERSION, 20, TAG_DONE);
	if (c) {
		aglMakeCurrent(c);
		check("an ES 2.0 context lists no ES 3.1 extension", !listed("GL_EXT_geometry_shader") && !listed("GL_EXT_texture_buffer"));
		aglDestroyContext(c);
	}
}

int main(void) {
	struct Window *win;
	void *ctx;
	ULONG err = 0;
	GLuint buf, vao, pTex, pColour;
	static const GLfloat whole[8] = {-1, -1, 1, -1, -1, 1, 1, 1};

	write_label("e06_ogles32");
	if (!OGLES3Open()) {
		printf("e06: FAIL no ogles3.library\n");
		return 20;
	}
	if (!(win = open_window("e06: ES 3.2 features"))) {
		printf("e06: FAIL no window\n");
		OGLES3Close();
		return 20;
	}
	ctx = aglCreateContextTags2(&err, OGLES3_CCT_WINDOW, (ULONG) win, OGLES3_CCT_PISTORM_ES_VERSION, 31, TAG_DONE);
	if (!ctx) {
		printf("e06: FAIL aglCreateContextTags2, error %lu\n", (unsigned long) err);
		CloseWindow(win);
		OGLES3Close();
		return 20;
	}
	aglMakeCurrent(ctx);
	glViewport(0, 0, WIDTH, HEIGHT);
	printf("e06: %s\n", (const char *) glGetString(GL_EXTENSIONS));
	glGenVertexArrays(1, &vao);
	glBindVertexArray(vao);
	glGenBuffers(1, &buf);
	glBindBuffer(GL_ARRAY_BUFFER, buf);
	glBufferData(GL_ARRAY_BUFFER, sizeof(whole), whole, GL_STATIC_DRAW);
	glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, 0);
	glEnableVertexAttribArray(0);
	pColour = link3("a colour program", quadVertex, NULL, colourFragment);
	pTex = link3("a texture program", quadVertex, NULL, texFragment);

	testExtensions();
	testBorder(pTex);
	testDrawBuffers();
	testCopyImage(pTex);
	testTextureBuffer();
	testAstc(pTex);
	testGeometry();
	testCubeArray();
	testStencil();
	testSamples();
	testAdvancedBlend();
	testFetch();
	testRobust(pColour);
	aglSwapBuffers();
	testTags(win);
	aglMakeCurrent(ctx);
	noError("the end");

	glDeleteProgram(pTex);
	glDeleteProgram(pColour);
	glDeleteBuffers(1, &buf);
	glDeleteVertexArrays(1, &vao);
	aglDestroyContext(ctx);
	CloseWindow(win);
	OGLES3Close();
	printf("e06: %s, %d failures\n", failures ? "FAIL" : "PASS", failures);
	return failures ? 10 : 0;
}
