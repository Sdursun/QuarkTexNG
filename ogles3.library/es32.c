#include "ogles2.h"
#include <exec/memory.h>
#include <proto/exec.h>

/*
 * OpenGL ES 3.2's features as extensions of an OpenGL ES 3.x context, as
 * ogles3 1.1 (ogles3.library 1.3) has them (docs/phase10-ogles3.md, "The
 * ogles3 1.1 interface"): the entries of its dispatch table after ES 3.1's.
 * The EXT, OES and KHR names of one function are the same function. What the
 * host's OpenGL has is asked for once per context (QT_OGLES2_C_Features) and
 * decides which extensions the context lists.
 */

/* glfuncs.c's and es3.c's entries these use. */
void ogles2_GLReadPixels(struct OGLES2Context *ctx, GLint x, GLint y, GLsizei width, GLsizei height, GLenum format, GLenum type,
	void *pixels);
void ogles2_GLGetIntegerv(struct OGLES2Context *ctx, GLenum pname, GLint *data);
void ogles2_GLGetUniformfv(struct OGLES2Context *ctx, GLuint program, GLint location, GLfloat *params);
void ogles2_GLGetUniformiv(struct OGLES2Context *ctx, GLuint program, GLint location, GLint *params);

/* --- What the context offers ---------------------------------------------- */

/* The host's QT_OGLES2_F_* bits; 0 with a host library older than these. */
static ULONG features(struct OGLES2Context *ctx) {
	if (!ctx || ctx->esVersion < 30) return 0;
	if (!ctx->features) ctx->features = (ULONG) ogles2_call(QT_OGLES2_C_Features, 0, 0, 0, 0, 0);
	return ctx->features;
}

/* The extensions beside glfuncs.c's fixed list: the least ES version and the
 * features each needs. */
static const struct {
	const char *name;
	UWORD since, needs;
} extensions32[] = {
	{"GL_EXT_blend_minmax", 30, QT_OGLES2_F_Known},
	{"GL_EXT_robustness", 30, QT_OGLES2_F_Known},
	{"GL_KHR_robustness", 30, QT_OGLES2_F_Known},
	{"GL_KHR_texture_compression_astc_ldr", 30, QT_OGLES2_F_Known},
	{"GL_EXT_texture_sRGB_decode", 30, QT_OGLES2_F_SrgbDecode},
	{"GL_EXT_texture_border_clamp", 30, QT_OGLES2_F_Desktop43},
	{"GL_OES_texture_border_clamp", 30, QT_OGLES2_F_Desktop43},
	{"GL_EXT_draw_buffers_indexed", 30, QT_OGLES2_F_Desktop43},
	{"GL_OES_draw_buffers_indexed", 30, QT_OGLES2_F_Desktop43},
	{"GL_EXT_copy_image", 30, QT_OGLES2_F_Desktop43},
	{"GL_OES_copy_image", 30, QT_OGLES2_F_Desktop43},
	{"GL_OES_sample_shading", 30, QT_OGLES2_F_Desktop43},
	{"GL_OES_sample_variables", 30, QT_OGLES2_F_Desktop43},
	{"GL_OES_shader_multisample_interpolation", 30, QT_OGLES2_F_Desktop43},
	{"GL_EXT_shader_framebuffer_fetch", 30, QT_OGLES2_F_Fetch},
	{"GL_KHR_blend_equation_advanced", 30, QT_OGLES2_F_AdvancedBlend},
	{"GL_KHR_blend_equation_advanced_coherent", 30, QT_OGLES2_F_CoherentBlend},
	{"GL_EXT_texture_cube_map_array", 31, QT_OGLES2_F_Desktop43},
	{"GL_OES_texture_cube_map_array", 31, QT_OGLES2_F_Desktop43},
	{"GL_EXT_texture_buffer", 31, QT_OGLES2_F_Desktop43},
	{"GL_OES_texture_buffer", 31, QT_OGLES2_F_Desktop43},
	{"GL_OES_texture_storage_multisample_2d_array", 31, QT_OGLES2_F_Desktop43},
	{"GL_OES_texture_stencil8", 31, QT_OGLES2_F_Stencil8},
	{"GL_EXT_geometry_shader", 31, QT_OGLES2_F_Desktop43},
	{"GL_OES_geometry_shader", 31, QT_OGLES2_F_Desktop43},
	{"GL_EXT_geometry_point_size", 31, QT_OGLES2_F_Desktop43},
	{"GL_OES_geometry_point_size", 31, QT_OGLES2_F_Desktop43},
	{"GL_EXT_shader_io_blocks", 31, QT_OGLES2_F_Desktop43},
	{"GL_OES_shader_io_blocks", 31, QT_OGLES2_F_Desktop43},
	{"GL_OES_shader_image_atomic", 31, QT_OGLES2_F_Desktop43}
};
#define EXTENSIONS32 (sizeof(extensions32) / sizeof(extensions32[0]))

static ULONG append(char *to, ULONG at, const char *text) {
	while (*text) {
		if (to) to[at] = *text;
		++at;
		++text;
	}
	return at;
}

/* glGetString(GL_EXTENSIONS) of an ES 3.x context: base and what the
 * context has of the list above, made at the first call and kept with the
 * context. */
const char *ogles2_extensions3(struct OGLES2Context *ctx, const char *base) {
	char *text = NULL;
	ULONG has, n;
	ULONG i;
	if (ctx->extensions) return ctx->extensions;
	if (!(has = features(ctx))) return base;
	for (;;) { /* once for the length, once for the text */
		n = append(text, 0, base);
		for (i = 0; i < EXTENSIONS32; ++i) {
			if (ctx->esVersion < extensions32[i].since || !(has & extensions32[i].needs)) continue;
			n = append(text, n, " ");
			n = append(text, n, extensions32[i].name);
		}
		if (text) break;
		if (!(text = AllocVec(n + 1, MEMF_ANY))) return base;
	}
	text[n] = 0;
	return ctx->extensions = text;
}

/* ASTC's formats, GL_COMPRESSED_RGBA_ASTC_4x4_KHR and on and their sRGB
 * twins: listed in ES 3.x contexts only, so added here to the host's. */
#define ASTC_FORMATS 14

static void hostGet(GLenum pname, GLint *data) {
	ULONG *w = qt_reserve(QT_OGLES2_GET_WORDS);
	w[0] = ((ULONG) QT_OGLES2_GET << 16) | QT_OGLES2_GET_WORDS;
	w[1] = QT_OGLES2_GET_Integer;
	w[2] = pname;
	w[3] = (ULONG) data;
	qt_flush();
}

/* glfuncs.c's localValue for the values these extensions add or change. */
int ogles2_value32(struct OGLES2Context *ctx, GLenum pname, GLint *value) {
	switch (pname) {
	case 0x86A2: /* GL_NUM_COMPRESSED_TEXTURE_FORMATS */
		if (!features(ctx)) return 0;
		*value = 0;
		hostGet(pname, value);
		*value += 2 * ASTC_FORMATS;
		return 1;
	case 0x8C2A: *value = (GLint) ctx->textureBuffer; return 1; /* GL_TEXTURE_BUFFER_BINDING */
	case 0x90F3: *value = GL_FALSE; return 1;                   /* GL_CONTEXT_ROBUST_ACCESS */
	case 0x8256: *value = 0x8261; return 1;                     /* GL_RESET_NOTIFICATION_STRATEGY: NO_RESET_NOTIFICATION */
	}
	return 0;
}

/* GL_COMPRESSED_TEXTURE_FORMATS after the host has written its own. */
void ogles2_addFormats(struct OGLES2Context *ctx, GLint *data) {
	GLint n = 0;
	int i;
	if (!features(ctx)) return;
	hostGet(0x86A2, &n);
	for (i = 0; i < ASTC_FORMATS; ++i) {
		data[n + i] = 0x93B0 + i;
		data[n + ASTC_FORMATS + i] = 0x93D0 + i;
	}
}

/* An entry whose extension the context does not list. */
static int lacks(struct OGLES2Context *ctx, ULONG needs) {
	if (features(ctx) & needs) return 0;
	ogles2_error(ctx, GL_INVALID_OPERATION);
	return 1;
}
#define LACKS43(ctx) lacks(ctx, QT_OGLES2_F_Desktop43)

/* --- Texture and sampler parameters: border colours ------------------------ */

#define GL_TEXTURE_BORDER_COLOR_ 0x1004

/* kind: QT_OGLES2_PV_*, _Sampler added for a sampler's. params: one word, or
 * the border colour's four, floats or integers as they are. */
void ogles2_parameterv(struct OGLES2Context *ctx, ULONG kind, ULONG object, GLenum pname, const void *params) {
	const ULONG *p = (const ULONG *) params;
	ULONG words[10] = {0};
	if (!p || LACKS43(ctx)) return;
	words[0] = kind;
	words[1] = object;
	words[2] = pname;
	words[3] = p[0];
	if (pname == GL_TEXTURE_BORDER_COLOR_) {
		words[4] = p[1];
		words[5] = p[2];
		words[6] = p[3];
	}
	ogles2_call10(QT_OGLES2_C_Parameterv, words);
}

static void getParameter(struct OGLES2Context *ctx, ULONG subop, ULONG object, GLenum pname, void *params) {
	if (params && !LACKS43(ctx)) ogles2_getParam(subop, object, pname, 0, params);
}

void ogles2_GLTexParameterIivEXT(struct OGLES2Context *ctx, GLenum target, GLenum pname, const GLint *params) {
	ogles2_parameterv(ctx, QT_OGLES2_PV_Iiv, target, pname, params);
}
void ogles2_GLTexParameterIuivEXT(struct OGLES2Context *ctx, GLenum target, GLenum pname, const GLuint *params) {
	ogles2_parameterv(ctx, QT_OGLES2_PV_Iuiv, target, pname, params);
}
void ogles2_GLGetTexParameterIivEXT(struct OGLES2Context *ctx, GLenum target, GLenum pname, GLint *params) {
	getParameter(ctx, QT_OGLES2_P_TexParameterIiv, target, pname, params);
}
void ogles2_GLGetTexParameterIuivEXT(struct OGLES2Context *ctx, GLenum target, GLenum pname, GLuint *params) {
	getParameter(ctx, QT_OGLES2_P_TexParameterIuiv, target, pname, params);
}
void ogles2_GLSamplerParameterIivEXT(struct OGLES2Context *ctx, GLuint sampler, GLenum pname, const GLint *param) {
	ogles2_parameterv(ctx, QT_OGLES2_PV_Sampler + QT_OGLES2_PV_Iiv, sampler, pname, param);
}
void ogles2_GLSamplerParameterIuivEXT(struct OGLES2Context *ctx, GLuint sampler, GLenum pname, const GLuint *param) {
	ogles2_parameterv(ctx, QT_OGLES2_PV_Sampler + QT_OGLES2_PV_Iuiv, sampler, pname, param);
}
void ogles2_GLGetSamplerParameterIivEXT(struct OGLES2Context *ctx, GLuint sampler, GLenum pname, GLint *params) {
	getParameter(ctx, QT_OGLES2_P_SamplerParameterIiv, sampler, pname, params);
}
void ogles2_GLGetSamplerParameterIuivEXT(struct OGLES2Context *ctx, GLuint sampler, GLenum pname, GLuint *params) {
	getParameter(ctx, QT_OGLES2_P_SamplerParameterIuiv, sampler, pname, params);
}
void ogles2_GLTexParameterIivOES(struct OGLES2Context *ctx, GLenum target, GLenum pname, const GLint *params) {
	ogles2_GLTexParameterIivEXT(ctx, target, pname, params);
}
void ogles2_GLTexParameterIuivOES(struct OGLES2Context *ctx, GLenum target, GLenum pname, const GLuint *params) {
	ogles2_GLTexParameterIuivEXT(ctx, target, pname, params);
}
void ogles2_GLGetTexParameterIivOES(struct OGLES2Context *ctx, GLenum target, GLenum pname, GLint *params) {
	ogles2_GLGetTexParameterIivEXT(ctx, target, pname, params);
}
void ogles2_GLGetTexParameterIuivOES(struct OGLES2Context *ctx, GLenum target, GLenum pname, GLuint *params) {
	ogles2_GLGetTexParameterIuivEXT(ctx, target, pname, params);
}
void ogles2_GLSamplerParameterIivOES(struct OGLES2Context *ctx, GLuint sampler, GLenum pname, const GLint *param) {
	ogles2_GLSamplerParameterIivEXT(ctx, sampler, pname, param);
}
void ogles2_GLSamplerParameterIuivOES(struct OGLES2Context *ctx, GLuint sampler, GLenum pname, const GLuint *param) {
	ogles2_GLSamplerParameterIuivEXT(ctx, sampler, pname, param);
}
void ogles2_GLGetSamplerParameterIivOES(struct OGLES2Context *ctx, GLuint sampler, GLenum pname, GLint *params) {
	ogles2_GLGetSamplerParameterIivEXT(ctx, sampler, pname, params);
}
void ogles2_GLGetSamplerParameterIuivOES(struct OGLES2Context *ctx, GLuint sampler, GLenum pname, GLuint *params) {
	ogles2_GLGetSamplerParameterIuivEXT(ctx, sampler, pname, params);
}

/* --- Blending per draw buffer ---------------------------------------------- */

void ogles2_GLEnableiEXT(struct OGLES2Context *ctx, GLenum target, GLuint index) {
	if (!LACKS43(ctx)) ogles2_call(QT_OGLES2_C_Enablei, target, index, 1, 0, 0);
}
void ogles2_GLDisableiEXT(struct OGLES2Context *ctx, GLenum target, GLuint index) {
	if (!LACKS43(ctx)) ogles2_call(QT_OGLES2_C_Enablei, target, index, 0, 0, 0);
}
GLboolean ogles2_GLIsEnablediEXT(struct OGLES2Context *ctx, GLenum target, GLuint index) {
	return LACKS43(ctx) ? GL_FALSE : (GLboolean) ogles2_call(QT_OGLES2_C_IsEnabledi, target, index, 0, 0, 0);
}
void ogles2_GLBlendEquationSeparateiEXT(struct OGLES2Context *ctx, GLuint buf, GLenum modeRGB, GLenum modeAlpha) {
	if (!LACKS43(ctx)) ogles2_call(QT_OGLES2_C_BlendEquationi, buf, modeRGB, modeAlpha, 0, 0);
}
void ogles2_GLBlendEquationiEXT(struct OGLES2Context *ctx, GLuint buf, GLenum mode) {
	ogles2_GLBlendEquationSeparateiEXT(ctx, buf, mode, mode);
}
void ogles2_GLBlendFuncSeparateiEXT(struct OGLES2Context *ctx, GLuint buf, GLenum srcRGB, GLenum dstRGB, GLenum srcAlpha,
		GLenum dstAlpha) {
	if (!LACKS43(ctx)) ogles2_call(QT_OGLES2_C_BlendFunci, buf, srcRGB, dstRGB, srcAlpha, dstAlpha);
}
void ogles2_GLBlendFunciEXT(struct OGLES2Context *ctx, GLuint buf, GLenum src, GLenum dst) {
	ogles2_GLBlendFuncSeparateiEXT(ctx, buf, src, dst, src, dst);
}
void ogles2_GLColorMaskiEXT(struct OGLES2Context *ctx, GLuint index, GLboolean r, GLboolean g, GLboolean b, GLboolean a) {
	if (!LACKS43(ctx)) ogles2_call(QT_OGLES2_C_ColorMaski, index, r, g, b, a);
}
void ogles2_GLEnableiOES(struct OGLES2Context *ctx, GLenum target, GLuint index) { ogles2_GLEnableiEXT(ctx, target, index); }
void ogles2_GLDisableiOES(struct OGLES2Context *ctx, GLenum target, GLuint index) { ogles2_GLDisableiEXT(ctx, target, index); }
GLboolean ogles2_GLIsEnablediOES(struct OGLES2Context *ctx, GLenum target, GLuint index) {
	return ogles2_GLIsEnablediEXT(ctx, target, index);
}
void ogles2_GLBlendEquationiOES(struct OGLES2Context *ctx, GLuint buf, GLenum mode) { ogles2_GLBlendEquationiEXT(ctx, buf, mode); }
void ogles2_GLBlendEquationSeparateiOES(struct OGLES2Context *ctx, GLuint buf, GLenum modeRGB, GLenum modeAlpha) {
	ogles2_GLBlendEquationSeparateiEXT(ctx, buf, modeRGB, modeAlpha);
}
void ogles2_GLBlendFunciOES(struct OGLES2Context *ctx, GLuint buf, GLenum src, GLenum dst) {
	ogles2_GLBlendFunciEXT(ctx, buf, src, dst);
}
void ogles2_GLBlendFuncSeparateiOES(struct OGLES2Context *ctx, GLuint buf, GLenum srcRGB, GLenum dstRGB, GLenum srcAlpha,
		GLenum dstAlpha) {
	ogles2_GLBlendFuncSeparateiEXT(ctx, buf, srcRGB, dstRGB, srcAlpha, dstAlpha);
}
void ogles2_GLColorMaskiOES(struct OGLES2Context *ctx, GLuint index, GLboolean r, GLboolean g, GLboolean b, GLboolean a) {
	ogles2_GLColorMaskiEXT(ctx, index, r, g, b, a);
}

/* The host's driver does the advanced equations; the barrier is for hosts
 * without the coherent extension. */
void ogles2_GLBlendBarrierKHR(struct OGLES2Context *ctx) {
	if (!lacks(ctx, QT_OGLES2_F_AdvancedBlend)) ogles2_call(QT_OGLES2_C_BlendBarrier, 0, 0, 0, 0, 0);
}

/* --- Robustness -------------------------------------------------------------
 * The host's context does not get lost under the program: no reset to report.
 * The sized reads check the room the program says it has. */

GLenum ogles2_GLGetGraphicsResetStatusEXT(struct OGLES2Context *ctx) { return GL_NO_ERROR; }
GLenum ogles2_GLGetGraphicsResetStatusKHR(struct OGLES2Context *ctx) { return GL_NO_ERROR; }

/* The bytes of one pixel, 0 for a pair glReadPixels does not take. */
static ULONG pixelBytes(GLenum format, GLenum type) {
	ULONG components, size;
	switch (type) {
	case 0x8363: case 0x8033: case 0x8034: return 2; /* GL_UNSIGNED_SHORT_5_6_5, _4_4_4_4, _5_5_5_1 */
	case 0x8368: case 0x8C3B: case 0x8C3E: case 0x84FA: return 4; /* the packed 32-bit ones */
	case GL_UNSIGNED_BYTE: case GL_BYTE: size = 1; break;
	case GL_UNSIGNED_SHORT: case GL_SHORT: case 0x140B: size = 2; break; /* GL_HALF_FLOAT */
	case GL_UNSIGNED_INT: case GL_INT: case GL_FLOAT: size = 4; break;
	default: return 0;
	}
	switch (format) {
	case GL_RGBA: case 0x8D99: case 0x80E1: components = 4; break; /* GL_RGBA_INTEGER, GL_BGRA_EXT */
	case GL_RGB: case 0x8D98: components = 3; break;
	case 0x8227: case 0x8228: case GL_LUMINANCE_ALPHA: components = 2; break; /* GL_RG, GL_RG_INTEGER */
	default: components = 1;
	}
	return components * size;
}

void ogles2_GLReadnPixelsKHR(struct OGLES2Context *ctx, GLint x, GLint y, GLsizei width, GLsizei height, GLenum format, GLenum type,
		GLsizei bufSize, void *data) {
	ULONG bytes = pixelBytes(format, type);
	if (width > 0 && height > 0 && bytes) {
		GLint alignment = 4, rowLength = 0, skipRows = 0, skipPixels = 0;
		ULONG stride;
		ogles2_GLGetIntegerv(ctx, 0x0D05, &alignment);  /* GL_PACK_ALIGNMENT */
		ogles2_GLGetIntegerv(ctx, 0x0D02, &rowLength);  /* GL_PACK_ROW_LENGTH */
		ogles2_GLGetIntegerv(ctx, 0x0D03, &skipRows);   /* GL_PACK_SKIP_ROWS */
		ogles2_GLGetIntegerv(ctx, 0x0D04, &skipPixels); /* GL_PACK_SKIP_PIXELS */
		if (alignment < 1) alignment = 1;
		stride = ((ULONG) (rowLength > 0 ? rowLength : width) * bytes + alignment - 1) / alignment * alignment;
		if (bufSize < 0 || stride * (skipRows + height - 1) + (skipPixels + width) * bytes > (ULONG) bufSize) {
			ogles2_error(ctx, GL_INVALID_OPERATION);
			return;
		}
	}
	ogles2_GLReadPixels(ctx, x, y, width, height, format, type, data);
}
void ogles2_GLReadnPixelsEXT(struct OGLES2Context *ctx, GLint x, GLint y, GLsizei width, GLsizei height, GLenum format, GLenum type,
		GLsizei bufSize, void *data) {
	ogles2_GLReadnPixelsKHR(ctx, x, y, width, height, format, type, bufSize, data);
}

/* Whether the uniform's values fit; GL_INVALID_OPERATION if not. */
static int uniformFits(struct OGLES2Context *ctx, GLuint program, GLint location, GLsizei bufSize) {
	GLint values = 1;
	ogles2_getParam(QT_OGLES2_P_UniformValues, program, (ULONG) location, 0, &values);
	if (bufSize >= 4 * values) return 1;
	ogles2_error(ctx, GL_INVALID_OPERATION);
	return 0;
}
void ogles2_GLGetnUniformfvKHR(struct OGLES2Context *ctx, GLuint program, GLint location, GLsizei bufSize, GLfloat *params) {
	if (uniformFits(ctx, program, location, bufSize)) ogles2_GLGetUniformfv(ctx, program, location, params);
}
void ogles2_GLGetnUniformivKHR(struct OGLES2Context *ctx, GLuint program, GLint location, GLsizei bufSize, GLint *params) {
	if (uniformFits(ctx, program, location, bufSize)) ogles2_GLGetUniformiv(ctx, program, location, params);
}
void ogles2_GLGetnUniformuivKHR(struct OGLES2Context *ctx, GLuint program, GLint location, GLsizei bufSize, GLuint *params) {
	ogles2_GLGetnUniformivKHR(ctx, program, location, bufSize, (GLint *) params);
}
void ogles2_GLGetnUniformfvEXT(struct OGLES2Context *ctx, GLuint program, GLint location, GLsizei bufSize, GLfloat *params) {
	ogles2_GLGetnUniformfvKHR(ctx, program, location, bufSize, params);
}
void ogles2_GLGetnUniformivEXT(struct OGLES2Context *ctx, GLuint program, GLint location, GLsizei bufSize, GLint *params) {
	ogles2_GLGetnUniformivKHR(ctx, program, location, bufSize, params);
}

/* --- Copies, buffer textures, multisample arrays, layered framebuffers ----- */

void ogles2_GLCopyImageSubDataEXT(struct OGLES2Context *ctx, GLuint srcName, GLenum srcTarget, GLint srcLevel, GLint srcX, GLint srcY,
		GLint srcZ, GLuint dstName, GLenum dstTarget, GLint dstLevel, GLint dstX, GLint dstY, GLint dstZ, GLsizei srcWidth,
		GLsizei srcHeight, GLsizei srcDepth) {
	ULONG *w;
	if (LACKS43(ctx)) return;
	w = qt_reserve(QT_OGLES2_COPY_IMAGE_WORDS);
	w[0] = ((ULONG) QT_OGLES2_COPY_IMAGE << 16) | QT_OGLES2_COPY_IMAGE_WORDS;
	w[1] = srcName;
	w[2] = srcTarget;
	w[3] = (ULONG) srcLevel;
	w[4] = (ULONG) srcX;
	w[5] = (ULONG) srcY;
	w[6] = (ULONG) srcZ;
	w[7] = dstName;
	w[8] = dstTarget;
	w[9] = (ULONG) dstLevel;
	w[10] = (ULONG) dstX;
	w[11] = (ULONG) dstY;
	w[12] = (ULONG) dstZ;
	w[13] = (ULONG) srcWidth;
	w[14] = (ULONG) srcHeight;
	w[15] = (ULONG) srcDepth;
	qt_flush();
}
void ogles2_GLCopyImageSubDataOES(struct OGLES2Context *ctx, GLuint srcName, GLenum srcTarget, GLint srcLevel, GLint srcX, GLint srcY,
		GLint srcZ, GLuint dstName, GLenum dstTarget, GLint dstLevel, GLint dstX, GLint dstY, GLint dstZ, GLsizei srcWidth,
		GLsizei srcHeight, GLsizei srcDepth) {
	ogles2_GLCopyImageSubDataEXT(ctx, srcName, srcTarget, srcLevel, srcX, srcY, srcZ, dstName, dstTarget, dstLevel, dstX, dstY, dstZ,
		srcWidth, srcHeight, srcDepth);
}

/* The buffer textures read the (fake) buffers through host copies
 * (host/ogles2.cpp, "Texture buffers"). */
void ogles2_GLTexBufferEXT(struct OGLES2Context *ctx, GLenum target, GLenum internalformat, GLuint buffer) {
	if (!LACKS43(ctx)) ogles2_call(QT_OGLES2_C_TexBuffer, target, internalformat, buffer, 0, 0);
}
void ogles2_GLTexBufferRangeEXT(struct OGLES2Context *ctx, GLenum target, GLenum internalformat, GLuint buffer, GLintptr offset,
		GLsizeiptr size) {
	if (LACKS43(ctx)) return;
	if (buffer && (offset < 0 || size <= 0)) {
		ogles2_error(ctx, GL_INVALID_VALUE);
		return;
	}
	ogles2_call(QT_OGLES2_C_TexBuffer, target, internalformat, buffer, (ULONG) offset, (ULONG) size);
}
void ogles2_GLTexBufferOES(struct OGLES2Context *ctx, GLenum target, GLenum internalformat, GLuint buffer) {
	ogles2_GLTexBufferEXT(ctx, target, internalformat, buffer);
}
void ogles2_GLTexBufferRangeOES(struct OGLES2Context *ctx, GLenum target, GLenum internalformat, GLuint buffer, GLintptr offset,
		GLsizeiptr size) {
	ogles2_GLTexBufferRangeEXT(ctx, target, internalformat, buffer, offset, size);
}

void ogles2_GLTexStorage3DMultisampleOES(struct OGLES2Context *ctx, GLenum target, GLsizei samples, GLenum internalformat,
		GLsizei width, GLsizei height, GLsizei depth, GLboolean fixedsamplelocations) {
	ULONG words[10] = {0};
	if (LACKS43(ctx)) return;
	words[0] = target;
	words[1] = (ULONG) samples;
	words[2] = internalformat;
	words[3] = (ULONG) width;
	words[4] = (ULONG) height;
	words[5] = (ULONG) depth;
	words[6] = fixedsamplelocations;
	ogles2_call10(QT_OGLES2_C_TexStorage3DMultisample, words);
}

void ogles2_GLMinSampleShadingOES(struct OGLES2Context *ctx, GLfloat value) {
	if (!LACKS43(ctx)) ogles2_call(QT_OGLES2_C_MinSampleShading, ogles2_floatWord(value), 0, 0, 0, 0);
}

void ogles2_GLFramebufferTextureEXT(struct OGLES2Context *ctx, GLenum target, GLenum attachment, GLuint texture, GLint level) {
	if (!LACKS43(ctx)) ogles2_call(QT_OGLES2_C_FramebufferTexture, target, attachment, texture, (ULONG) level, 0);
}
void ogles2_GLFramebufferTextureOES(struct OGLES2Context *ctx, GLenum target, GLenum attachment, GLuint texture, GLint level) {
	ogles2_GLFramebufferTextureEXT(ctx, target, attachment, texture, level);
}
