/*
 * Commands of QuarkTex's ogles2.library for the host (host/ogles2.cpp),
 * beside the OpenGL, Warp3D and minigl ones. Same format: the header word is
 * (opcode << 16) | word count, arguments are 32-bit big-endian words,
 * addresses are Amiga addresses, GL constants are OpenGL's own (GLES2's
 * tokens already are, docs/phase9-ogles2.md).
 *
 * Shaders, programs and their scalar entries (CreateShader, CompileShader,
 * AttachShader, LinkProgram, UseProgram, ...) go through the host's real
 * OpenGL 3.3 core objects directly -- their IDs are plain GLuint results,
 * no byte order concern, so they are hand-written 68k <-> host wrappers
 * with no new opcode (ogles2.library/glfuncs.c calls the host's existing
 * _gl<Name> encoders, generated from gl/glFuncs.txt, the same ones Warp3D
 * uses). Only entries below need their own opcode: ones whose pointed-to
 * data is multi-byte (float/int/short) and so needs byte order handled, or
 * whose Amiga-side pointer only makes sense resolved against GLES2's own
 * state (a bound buffer).
 *
 * Buffers (stage 2): GL_ARRAY_BUFFER/GL_ELEMENT_ARRAY_BUFFER data is kept as
 * a raw (still big-endian) copy on the host, one per name QT_OGLES2_GEN_
 * BUFFERS made up (host/ogles2.cpp's own small-integer names, not real
 * GL buffer objects): the element type is not known until glVertexAttrib-
 * Pointer or glDrawElements names it, so the byte order conversion happens
 * then, the same way minigl.library's vertex arrays are converted at draw
 * time (host/mgl.cpp) rather than when the application hands them over.
 */
#ifndef QUARKTEX_OGLESCMD_H
#define QUARKTEX_OGLESCMD_H

#define QT_OGLES2_FIRST 0xA000

/* glShaderSource: shader, address of one NUL-terminated GLSL ES string.
 * count > 1 or an explicit length (shaders given as several chunks, or not
 * NUL-terminated) are not supported yet: every known caller, including the
 * ogles2 SDK's own examples, passes one whole, NUL-terminated string. */
#define QT_OGLES2_SHADER_SOURCE 0xA000
#define QT_OGLES2_SHADER_SOURCE_WORDS 3

/* glGenBuffers/glDeleteBuffers: n, address of n big-endian GLuint names.
 * The names are QuarkTex's own (1, 2, 3, ...), not host GL buffer names. */
#define QT_OGLES2_GEN_BUFFERS 0xA001
#define QT_OGLES2_GEN_BUFFERS_WORDS 3
#define QT_OGLES2_DELETE_BUFFERS 0xA002
#define QT_OGLES2_DELETE_BUFFERS_WORDS 3

/* glBindBuffer: 68k-side only (ogles2.library keeps the bindings per
 * context, docs/multitasking.md); the commands below name the buffer.
 * 0xA003 was QT_OGLES2_BIND_BUFFER up to protocol 10.
 *
 * glBufferData: buffer name, size, address of size bytes
 * (big-endian, kept as given -- converted at draw time), usage (ignored,
 * nothing here streams). */
#define QT_OGLES2_BUFFER_DATA 0xA004
#define QT_OGLES2_BUFFER_DATA_WORDS 5

/* glVertexAttribPointer, glEnable/DisableVertexAttribArray: 68k-side only
 * (minigl.library's own vertex arrays work the same way, host/mgl.cpp): the
 * pointer is kept, by index, on the 68k side and only reaches the host as
 * part of a QT_OGLES2_DRAW, where the buffer or Amiga memory it names is
 * read and converted. No opcode of their own.
 *
 * glDrawArrays/glDrawElements with QT_OGLES2_MAX_ATTRIBS vertex attributes
 * resolved and converted from the (fake) bound buffers or Amiga memory:
 * mode, first, count, index type (0 for glDrawArrays, else GL_UNSIGNED_
 * BYTE/SHORT), index buffer name (0: indices is an Amiga address; GLES2
 * reads element indices from a bound GL_ELEMENT_ARRAY_BUFFER, so this
 * follows glVertexAttribPointer's own buffer-or-address rule), indices;
 * then per attribute: enabled, size, type, normalized, stride, buffer name
 * (0: pointer is an Amiga address), pointer/offset. */
/* Since protocol 12 (ogles3.library, docs/phase10-ogles3.md): 16
 * attributes, instances (0 or 1: one) after indices, and per attribute an
 * eighth word, its divisor; the enabled word's bit 1 marks an integer
 * attribute (glVertexAttribIPointer), handed to the shaders unconverted. */
#define QT_OGLES2_MAX_ATTRIBS 16
#define QT_OGLES2_DRAW 0xA006
#define QT_OGLES2_DRAW_WORDS (8 + 8 * QT_OGLES2_MAX_ATTRIBS)

/*
 * Shaders, programs and uniforms: real OpenGL 2.0 core entries (gl3.h, the
 * same dynamically loaded set ffp.cpp uses), all scalar or GLchar* (plain
 * bytes, no order to convert) -- so every one of them fits a few generic
 * shapes, by subop (host/ogles2.cpp), rather than one opcode each.
 */

/* word0, word1: scalar arguments, raw 32-bit words (an enum/int/uint as
 * given, a float as its bit pattern read with c.f() where the subop takes
 * one); result: the call's return value (0 for void ones). */
#define QT_OGLES2_SIMPLE 0xA010
#define QT_OGLES2_SIMPLE_WORDS 4
enum {
	QT_OGLES2_S_CreateShader, QT_OGLES2_S_DeleteShader, QT_OGLES2_S_CompileShader,
	QT_OGLES2_S_AttachShader, QT_OGLES2_S_DetachShader, QT_OGLES2_S_CreateProgram,
	QT_OGLES2_S_DeleteProgram, QT_OGLES2_S_LinkProgram, QT_OGLES2_S_UseProgram,
	QT_OGLES2_S_ValidateProgram, QT_OGLES2_S_IsShader, QT_OGLES2_S_IsProgram
};

/* program/index, name (an Amiga address, read as a NUL-terminated string):
 * BindAttribLocation (index used), GetAttribLocation, GetUniformLocation
 * (index ignored, result their return value). */
#define QT_OGLES2_NAME 0xA011
#define QT_OGLES2_NAME_WORDS 5
enum {
	QT_OGLES2_N_BindAttribLocation, QT_OGLES2_N_GetAttribLocation, QT_OGLES2_N_GetUniformLocation,
	QT_OGLES2_N_GetUniformBlockIndex, QT_OGLES2_N_GetFragDataLocation
};

/* location, v0..v3 (int or float bit patterns, by subop): glUniform1f..4f,
 * 1i..4i. */
#define QT_OGLES2_UNIFORM 0xA012
#define QT_OGLES2_UNIFORM_WORDS 7
enum {
	QT_OGLES2_U_1F, QT_OGLES2_U_2F, QT_OGLES2_U_3F, QT_OGLES2_U_4F,
	QT_OGLES2_U_1I, QT_OGLES2_U_2I, QT_OGLES2_U_3I, QT_OGLES2_U_4I
};
/* glUniform{1,2,3,4}ui (ogles3.library): after QT_OGLES2_UNIFORM_V's
 * matrix subops below, so the vector forms can share them. */

/* glGetShaderiv/glGetProgramiv: id, pname, address of one GLint (swapped
 * explicitly, unlike the generic command buffer's raw pointer forwarding). */
#define QT_OGLES2_GET_IV 0xA013
#define QT_OGLES2_GET_IV_WORDS 5
enum { QT_OGLES2_G_Shader, QT_OGLES2_G_Program };

/* glGetShaderInfoLog/glGetProgramInfoLog: subop (QT_OGLES2_G_Shader/
 * Program, as QT_OGLES2_GET_IV's), id, bufSize, address of one GLsizei (the
 * length actually written, swapped explicitly; 0: not wanted), address of
 * bufSize bytes for the text (plain bytes, no order to convert). */
#define QT_OGLES2_GET_LOG 0xA014
#define QT_OGLES2_GET_LOG_WORDS 6

/*
 * Textures and framebuffers (stage 2, cube/boingocean): real host OpenGL
 * objects, the same as shaders and programs (above). glTexImage2D's pixel
 * data is converted as glTexSubImage2D's is (QT_OGLES2_TEX_SUB_IMAGE_2D).
 */

/* glGenTextures/glDeleteTextures, glGenFramebuffers/glDeleteFramebuffers,
 * glGenRenderbuffers/glDeleteRenderbuffers: kind (QT_OGLES2_K_*), n, address
 * of n big-endian GLuint names (real host ones here, unlike QT_OGLES2_GEN_
 * BUFFERS's fake ones -- textures and framebuffers do not need converting
 * at draw time the way buffer data does). */
#define QT_OGLES2_GEN 0xA015
#define QT_OGLES2_GEN_WORDS 4
#define QT_OGLES2_DELETE 0xA016
#define QT_OGLES2_DELETE_WORDS 4
enum {
	QT_OGLES2_K_Texture, QT_OGLES2_K_Framebuffer, QT_OGLES2_K_Renderbuffer, QT_OGLES2_K_Sampler, QT_OGLES2_K_Query,
	QT_OGLES2_K_TransformFeedback
};

/* glBindTexture, glActiveTexture, glGenerateMipmap, glTexParameteri,
 * glBindFramebuffer, glBindRenderbuffer, glFramebufferTexture2D,
 * glFramebufferRenderbuffer, glCheckFramebufferStatus (result: its return
 * value): subop, w0..w9 (an enum/int/uint as given; unused trailing words
 * ignored; ten since protocol 12, for glBlitFramebuffer). */
#define QT_OGLES2_CALL 0xA017
#define QT_OGLES2_CALL_WORDS 12
enum {
	QT_OGLES2_C_BindTexture, QT_OGLES2_C_ActiveTexture, QT_OGLES2_C_GenerateMipmap, QT_OGLES2_C_TexParameteri,
	QT_OGLES2_C_BindFramebuffer, QT_OGLES2_C_BindRenderbuffer, QT_OGLES2_C_FramebufferTexture2D,
	QT_OGLES2_C_FramebufferRenderbuffer, QT_OGLES2_C_CheckFramebufferStatus, QT_OGLES2_C_RenderbufferStorage
};

/* glTexImage2D: target, level, internalformat, width, height, border,
 * format, type, address of the pixel data (0: NULL, as for a render
 * target's own storage). */
#define QT_OGLES2_TEX_IMAGE_2D 0xA018
#define QT_OGLES2_TEX_IMAGE_2D_WORDS 10

/* glUniformMatrix4fv: location, count, transpose (ignored: always sent
 * column-major, as OpenGL's own uniforms are, so a transposed matrix is
 * swapped on the 68k side instead, gl/gl.c's LoadMatrixf/MultMatrixf
 * already do for the fixed-function matrix stack), address of 16 * count
 * big-endian floats. */
#define QT_OGLES2_UNIFORM_MATRIX4FV 0xA019
#define QT_OGLES2_UNIFORM_MATRIX4FV_WORDS 5

/*
 * The rest of GLES2 (stage 3). Entries GL 1.1 already has with no pointer
 * argument (glBlendFunc, glStencilOp, glPixelStorei, glCopyTexImage2D, ...)
 * use the existing _gl<Name> encoders, as stage 1's do; vertex attribute
 * state queries and glMapBufferOES are answered on the 68k side.
 *
 * QT_OGLES2_CALL's later subops: glBlendColor and glSampleCoverage take
 * float words (bit patterns, read with c.f()); glVertexAttrib4f is index,
 * x, y, z, w (glVertexAttrib1f..4fv all become it, GLES2's own defaults of
 * 0, 0, 0, 1 filled in on the 68k side); glIsBuffer asks about QuarkTex's
 * fake buffers (QT_OGLES2_GEN_BUFFERS).
 *
 * QT_OGLES2_DRAW's "first" is the base vertex of an indexed draw (glDraw-
 * ElementsBaseVertexOES; 0 from glDrawElements), added to every index.
 */
enum {
	QT_OGLES2_C_BlendColor = QT_OGLES2_C_RenderbufferStorage + 1, QT_OGLES2_C_BlendEquation,
	QT_OGLES2_C_BlendEquationSeparate, QT_OGLES2_C_BlendFuncSeparate, QT_OGLES2_C_StencilFuncSeparate,
	QT_OGLES2_C_StencilMaskSeparate, QT_OGLES2_C_StencilOpSeparate, QT_OGLES2_C_SampleCoverage,
	QT_OGLES2_C_IsFramebuffer, QT_OGLES2_C_IsRenderbuffer, QT_OGLES2_C_IsBuffer, QT_OGLES2_C_VertexAttrib4f,
	QT_OGLES2_C_ProvokingVertex
};

/* glUniform{1,2,3,4}{f,i}v (QT_OGLES2_UNIFORM's subops) and glUniformMatrix
 * {2,3,4}fv (below; transpose is GL_FALSE in GLES2, so not sent): subop,
 * location, count, address of count vectors or matrices of big-endian
 * floats or ints. */
#define QT_OGLES2_UNIFORM_V 0xA01A
#define QT_OGLES2_UNIFORM_V_WORDS 6
enum {
	QT_OGLES2_U_M2 = QT_OGLES2_U_4I + 1, QT_OGLES2_U_M3, QT_OGLES2_U_M4,
	/* OpenGL ES 3.0 (since protocol 12, with transpose as the last word,
	 * which ES 3.0 allows for every matrix): */
	QT_OGLES2_U_1UI, QT_OGLES2_U_2UI, QT_OGLES2_U_3UI, QT_OGLES2_U_4UI,
	QT_OGLES2_U_M2x3, QT_OGLES2_U_M3x2, QT_OGLES2_U_M2x4, QT_OGLES2_U_M4x2, QT_OGLES2_U_M3x4, QT_OGLES2_U_M4x3
};

/* glBufferSubData: buffer name, offset, size, address of size bytes, kept
 * big-endian as glBufferData's are. QT_OGLES2_READ_BUFFER is the reverse,
 * for glMapBufferOES: the buffer's bytes offset to
 * offset + size copied to the address. */
#define QT_OGLES2_BUFFER_SUB_DATA 0xA01B
#define QT_OGLES2_BUFFER_SUB_DATA_WORDS 5
#define QT_OGLES2_READ_BUFFER 0xA01C
#define QT_OGLES2_READ_BUFFER_WORDS 5

/* glGetIntegerv/glGetFloatv/glGetBooleanv: kind, pname, address the host
 * writes the value(s) to, as many as pname has (big-endian ints or floats,
 * GLboolean bytes). GLES2-only pnames the host's desktop core profile does
 * not have are answered from their desktop equivalents. */
#define QT_OGLES2_GET 0xA01D
#define QT_OGLES2_GET_WORDS 4
enum { QT_OGLES2_GET_Integer, QT_OGLES2_GET_Float, QT_OGLES2_GET_Boolean };

/* glGetTexParameter{i,f}v, glGetRenderbufferParameteriv, glGetFramebuffer-
 * AttachmentParameteriv, glGetBufferParameteriv (a fake buffer's), glGet-
 * Uniform{f,i}v: subop, w0..w2 (their scalar arguments in order: target,
 * pname; target, attachment, pname; buffer name, pname; program,
 * location), address of the
 * result(s), big-endian. A uniform's value count comes from its type. */
#define QT_OGLES2_GET_PARAM 0xA01E
#define QT_OGLES2_GET_PARAM_WORDS 6
enum {
	QT_OGLES2_P_TexParameteriv, QT_OGLES2_P_TexParameterfv, QT_OGLES2_P_RenderbufferParameteriv,
	QT_OGLES2_P_FramebufferAttachmentParameteriv, QT_OGLES2_P_BufferParameteriv, QT_OGLES2_P_Uniformfv,
	QT_OGLES2_P_Uniformiv,
	/* OpenGL ES 3.0: glGetQueryiv (target, pname), glGetQueryObjectuiv (id,
	 * pname), glGetSamplerParameter{i,f}v (sampler, pname), glGetActive-
	 * UniformBlockiv (program, index, pname; GL_UNIFORM_BLOCK_ACTIVE_UNIFORM_
	 * INDICES gives as many as the block has), glGetIntegeri_v (target,
	 * index: the buffer bindings are the fake buffers' names). */
	QT_OGLES2_P_Queryiv, QT_OGLES2_P_QueryObjectuiv, QT_OGLES2_P_SamplerParameteriv, QT_OGLES2_P_SamplerParameterfv,
	QT_OGLES2_P_ActiveUniformBlockiv, QT_OGLES2_P_Integeri_v
};

/* glGetActiveAttrib/glGetActiveUniform: subop, program, index, bufSize,
 * addresses of the length, size and type (big-endian, each 0 if not
 * wanted) and of bufSize bytes for the name. */
#define QT_OGLES2_GET_ACTIVE 0xA01F
#define QT_OGLES2_GET_ACTIVE_WORDS 9
enum { QT_OGLES2_A_Attrib, QT_OGLES2_A_Uniform, QT_OGLES2_A_TransformFeedbackVarying, QT_OGLES2_A_UniformBlockName };

/* glGetAttachedShaders: program, maxCount, address of the count (0 if not
 * wanted), address of maxCount GLuints. */
#define QT_OGLES2_GET_ATTACHED_SHADERS 0xA020
#define QT_OGLES2_GET_ATTACHED_SHADERS_WORDS 5

/* glGetShaderSource: QT_OGLES2_GET_LOG with this subop. */
enum { QT_OGLES2_G_ShaderSource = QT_OGLES2_G_Program + 1 };

/* glTexSubImage2D: target, level, xoffset, yoffset, width, height, format,
 * type, address of the pixel data. GL_UNSIGNED_BYTE pixels are forwarded
 * as given; the 16-bit types (GL_UNSIGNED_SHORT_5_6_5, 4_4_4_4, 5_5_5_1,
 * GL_UNSIGNED_SHORT) and 32-bit ones (GL_UNSIGNED_INT, _24_8) are swapped.
 * GL_ALPHA/LUMINANCE/LUMINANCE_ALPHA are
 * (gone from desktop core profiles) stored as GL_RED/GL_RG with a swizzle. */
#define QT_OGLES2_TEX_SUB_IMAGE_2D 0xA021
#define QT_OGLES2_TEX_SUB_IMAGE_2D_WORDS 10

/* glReadPixels: x, y, width, height, format, type, address the host reads
 * into (16-bit packed types swapped afterwards). */
#define QT_OGLES2_READ_PIXELS 0xA022
#define QT_OGLES2_READ_PIXELS_WORDS 8

/* glDrawBuffersEXT: n, address of n big-endian GLenums. */
#define QT_OGLES2_DRAW_BUFFERS 0xA023
#define QT_OGLES2_DRAW_BUFFERS_WORDS 3

/*
 * OpenGL ES 3.0 (ogles3.library, docs/phase10-ogles3.md, protocol 12).
 * Vertex array objects are 68k-side state, as the attributes are; samplers
 * and queries are real host objects (QT_OGLES2_GEN's kinds).
 */
enum {
	QT_OGLES2_C_UniformBlockBinding = QT_OGLES2_C_ProvokingVertex + 1, QT_OGLES2_C_BindSampler,
	QT_OGLES2_C_SamplerParameteri, QT_OGLES2_C_SamplerParameterf, QT_OGLES2_C_IsSampler,
	QT_OGLES2_C_TexStorage2D, QT_OGLES2_C_TexStorage3D, QT_OGLES2_C_FramebufferTextureLayer,
	QT_OGLES2_C_RenderbufferStorageMultisample, QT_OGLES2_C_BlitFramebuffer, QT_OGLES2_C_VertexAttribI4i,
	QT_OGLES2_C_VertexAttribI4ui, QT_OGLES2_C_CopyTexSubImage3D,
	/* Queries and transform feedback: glBeginTransformFeedback binds the
	 * host's capture buffers for the buffers bound (QT_OGLES2_BIND_BUFFER_
	 * RANGE with GL_TRANSFORM_FEEDBACK_BUFFER), glEndTransformFeedback
	 * copies what was captured back into them, every 32-bit word swapped. */
	QT_OGLES2_C_BeginQuery, QT_OGLES2_C_EndQuery, QT_OGLES2_C_IsQuery, QT_OGLES2_C_BeginTransformFeedback,
	QT_OGLES2_C_EndTransformFeedback, QT_OGLES2_C_PauseTransformFeedback, QT_OGLES2_C_ResumeTransformFeedback,
	QT_OGLES2_C_BindTransformFeedback, QT_OGLES2_C_IsTransformFeedback,
	/* OpenGL ES 3.1 (stage 3): storage and atomic counter buffers are bound
	 * as uniform buffers are (QT_OGLES2_BIND_BUFFER_RANGE); what a dispatch
	 * or draw may have written into them is read back into the fake
	 * buffers when something else reads those. */
	QT_OGLES2_C_DispatchCompute, QT_OGLES2_C_MemoryBarrier, QT_OGLES2_C_BindImageTexture,
	QT_OGLES2_C_Has43, /* whether the host's core contexts are OpenGL 4.3 (ES 3.1 contexts) */
	/* The rest of OpenGL ES 3.1 (stage 3b): program pipelines are real host
	 * objects (QT_OGLES2_K_ProgramPipeline); glProgramParameteri passes
	 * GL_PROGRAM_SEPARABLE on (glCreateShaderProgramv is made of it on the
	 * 68k side). glTexStorage2DMultisample: target, samples, internal-
	 * format, width, height, fixedsamplelocations. */
	QT_OGLES2_C_ProgramParameteri, QT_OGLES2_C_BindProgramPipeline, QT_OGLES2_C_UseProgramStages,
	QT_OGLES2_C_ActiveShaderProgram, QT_OGLES2_C_ValidateProgramPipeline, QT_OGLES2_C_IsProgramPipeline,
	QT_OGLES2_C_TexStorage2DMultisample, QT_OGLES2_C_SampleMaski, QT_OGLES2_C_FramebufferParameteri,
	/* glClipControlEXT: origin, depth; returns 1 if the host has
	 * glClipControl (OpenGL 4.5), 0 if not (nothing changed). */
	QT_OGLES2_C_ClipControl,
	/* Multisampling for the context (OGLES2_CCT_PISTORM_MSAA or
	 * ENV:OGLES2/MSAA): samples; returns the samples the host uses, 0 for
	 * none (a host without it answers 0 too). Framebuffers with a depth or
	 * stencil attachment, 0 included, are drawn multisampled
	 * (host/ogles2.cpp, "MSAA"). Sent only when asked for. */
	QT_OGLES2_C_Msaa
};
enum { QT_OGLES2_K_ProgramPipeline = QT_OGLES2_K_TransformFeedback + 1 };
/* glGetProgramPipelineInfoLog: QT_OGLES2_GET_LOG with this subop. */
enum { QT_OGLES2_G_ProgramPipeline = QT_OGLES2_G_ShaderSource + 1 };
/* QT_OGLES2_GET_PARAM (ES 3.1): glGetProgramPipelineiv (pipeline, pname),
 * glGetMultisamplefv (pname, index; two floats), glGetTexLevelParameter
 * {i,f}v (target, level, pname), glGetFramebufferParameteriv (target,
 * pname). */
enum {
	QT_OGLES2_P_ProgramPipelineiv = QT_OGLES2_P_Integeri_v + 1, QT_OGLES2_P_Multisamplefv, QT_OGLES2_P_TexLevelParameteriv,
	QT_OGLES2_P_TexLevelParameterfv, QT_OGLES2_P_FramebufferParameteriv
};

/* glTexImage3D: target, level, internalformat, width, height, depth,
 * border, format, type, address of the pixel data (0: NULL). Pixel types as
 * QT_OGLES2_TEX_SUB_IMAGE_2D's, and ES 3.0's: GL_HALF_FLOAT, GL_FLOAT,
 * GL_(UNSIGNED_)BYTE/SHORT/INT, the packed 32-bit ones. */
#define QT_OGLES2_TEX_IMAGE_3D 0xA024
#define QT_OGLES2_TEX_IMAGE_3D_WORDS 11
/* glTexSubImage3D: target, level, xoffset, yoffset, zoffset, width, height,
 * depth, format, type, address of the pixel data. */
#define QT_OGLES2_TEX_SUB_IMAGE_3D 0xA025
#define QT_OGLES2_TEX_SUB_IMAGE_3D_WORDS 12

/* glClearBuffer{iv,uiv,fv}: subop, buffer, drawbuffer, address of the
 * value(s), big-endian; glClearBufferfi: subop, buffer, drawbuffer, depth
 * (a float word), stencil. */
#define QT_OGLES2_CLEAR_BUFFER 0xA026
#define QT_OGLES2_CLEAR_BUFFER_WORDS 6
enum { QT_OGLES2_CB_iv, QT_OGLES2_CB_uiv, QT_OGLES2_CB_fv, QT_OGLES2_CB_fi };

/* glBindBufferBase/glBindBufferRange for GL_UNIFORM_BUFFER: target, index,
 * buffer name, offset, size (0: all of it). The host keeps a copy of the
 * buffer with every 32-bit word swapped (all std140 data is 32-bit words)
 * and binds that at each draw. */
#define QT_OGLES2_BIND_BUFFER_RANGE 0xA027
#define QT_OGLES2_BIND_BUFFER_RANGE_WORDS 6

/* glCopyBufferSubData: read buffer name, write buffer name, read offset,
 * write offset, size. */
#define QT_OGLES2_COPY_BUFFER_SUB_DATA 0xA028
#define QT_OGLES2_COPY_BUFFER_SUB_DATA_WORDS 6

/* glTransformFeedbackVaryings: program, count, address of count big-endian
 * addresses of NUL-terminated names, bufferMode. */
#define QT_OGLES2_TRANSFORM_FEEDBACK_VARYINGS 0xA029
#define QT_OGLES2_TRANSFORM_FEEDBACK_VARYINGS_WORDS 5
/* glGetUniformIndices: program, count, address of the names' addresses (as
 * above), address of count GLuints written. */
#define QT_OGLES2_UNIFORM_INDICES 0xA02A
#define QT_OGLES2_UNIFORM_INDICES_WORDS 5
/* glGetActiveUniformsiv: program, count, address of count big-endian
 * indices, pname, address of count GLints written. */
#define QT_OGLES2_ACTIVE_UNIFORMS_IV 0xA02B
#define QT_OGLES2_ACTIVE_UNIFORMS_IV_WORDS 6

/* glProgramUniform* (OpenGL ES 3.1): QT_OGLES2_UNIFORM_V's subops and
 * words with the program after the subop: subop, program, location, count,
 * address of the values (the scalar forms too: their values are put in an
 * array on the 68k), transpose. */
#define QT_OGLES2_PROGRAM_UNIFORM_V 0xA02C
#define QT_OGLES2_PROGRAM_UNIFORM_V_WORDS 7

/* The program interface queries (OpenGL ES 3.1): subop, program,
 * programInterface, index (R_Interfaceiv: pname), address (R_Index,
 * R_Location: of the NUL-terminated name; R_iv: of propCount big-endian
 * props), propCount, bufSize (R_Name: bytes, R_iv: GLints), address of the
 * length written (0: not wanted), address of the output (R_Interfaceiv:
 * one GLint; R_Name: the name; R_iv: the GLints). R_Index and R_Location
 * return their value. */
#define QT_OGLES2_PROGRAM_RESOURCE 0xA02D
#define QT_OGLES2_PROGRAM_RESOURCE_WORDS 10
enum { QT_OGLES2_R_Interfaceiv, QT_OGLES2_R_Index, QT_OGLES2_R_Location, QT_OGLES2_R_Name, QT_OGLES2_R_iv };

/* glCompressedTex{,Sub}Image{2D,3D}: subop, target, level, internalformat
 * (CT_Image*) or xoffset (CT_Sub*), yoffset, zoffset, width, height, depth,
 * format (CT_Sub*), imageSize, address of the data. The blocks are byte
 * streams and go to the host as they are. The formats offered are OpenGL ES
 * 3.0's ETC2/EAC ones and ETC1 (GL_OES_compressed_ETC1_RGB8_texture, taken
 * as ETC2 RGB8, of which it is a subset), with a 4.3 host only. */
#define QT_OGLES2_COMPRESSED_TEX 0xA02E
#define QT_OGLES2_COMPRESSED_TEX_WORDS 13
enum { QT_OGLES2_CT_Image2D, QT_OGLES2_CT_Sub2D, QT_OGLES2_CT_Image3D, QT_OGLES2_CT_Sub3D };

/*
 * OpenGL ES 3.2's features as extensions of ES 3.x contexts (ogles3.library
 * 1.3, docs/phase10-ogles3.md, "The ogles3 1.1 interface"). The protocol
 * stays 12: a host library without these answers 0 to QT_OGLES2_C_Features
 * and the library then does not list the extensions that need them.
 *
 * C_Features: returns QT_OGLES2_F_* bits. C_Enablei: cap, index, on (1/0).
 * C_IsEnabledi: cap, index. C_ColorMaski: index, r, g, b, a. C_Blend-
 * Equationi: buffer, RGB mode, alpha mode. C_BlendFunci: buffer, source RGB,
 * destination RGB, source alpha, destination alpha. C_FramebufferTexture:
 * target, attachment, texture, level (all layers). C_TexStorage3D-
 * Multisample: target, samples, internalformat, width, height, depth,
 * fixedsamplelocations. C_MinSampleShading: a float word. C_TexBuffer:
 * target, internalformat, (fake) buffer name, offset, size (0: all of it).
 * C_Parameterv: QT_OGLES2_PV_* with _Sampler added for a sampler's, target
 * or sampler, pname, four values (raw words: GL_TEXTURE_BORDER_COLOR's, or
 * one).
 */
enum {
	QT_OGLES2_C_Features = QT_OGLES2_C_Msaa + 1, QT_OGLES2_C_Enablei, QT_OGLES2_C_IsEnabledi, QT_OGLES2_C_ColorMaski,
	QT_OGLES2_C_BlendEquationi, QT_OGLES2_C_BlendFunci, QT_OGLES2_C_FramebufferTexture, QT_OGLES2_C_TexStorage3DMultisample,
	QT_OGLES2_C_MinSampleShading, QT_OGLES2_C_BlendBarrier, QT_OGLES2_C_TexBuffer, QT_OGLES2_C_Parameterv
};
enum {
	QT_OGLES2_F_Known = 1,          /* the host library knows this section at all */
	QT_OGLES2_F_Desktop43 = 2,      /* everything here OpenGL 4.3 has */
	QT_OGLES2_F_AdvancedBlend = 4,  /* GL_KHR_blend_equation_advanced */
	QT_OGLES2_F_CoherentBlend = 8,  /* ... _coherent */
	QT_OGLES2_F_Fetch = 16,         /* GL_EXT_shader_framebuffer_fetch */
	QT_OGLES2_F_SrgbDecode = 32,    /* GL_EXT_texture_sRGB_decode */
	QT_OGLES2_F_Stencil8 = 64,      /* GL_ARB_texture_stencil8 */
	QT_OGLES2_F_Astc = 128          /* the host's own GL_KHR_texture_compression_astc_ldr (else host/astc.cpp decodes) */
};
enum { QT_OGLES2_PV_fv, QT_OGLES2_PV_iv, QT_OGLES2_PV_Iiv, QT_OGLES2_PV_Iuiv, QT_OGLES2_PV_Sampler };
/* QT_OGLES2_GET_PARAM: glGet{Tex,Sampler}ParameterI{i,ui}v (target or
 * sampler, pname; GL_TEXTURE_BORDER_COLOR gives four values, from the older
 * parameter queries too), and the number of values glGetUniform* gives for
 * (program, location). */
enum {
	QT_OGLES2_P_TexParameterIiv = QT_OGLES2_P_FramebufferParameteriv + 1, QT_OGLES2_P_TexParameterIuiv,
	QT_OGLES2_P_SamplerParameterIiv, QT_OGLES2_P_SamplerParameterIuiv, QT_OGLES2_P_UniformValues
};

/* glCopyImageSubData: its fifteen arguments. */
#define QT_OGLES2_COPY_IMAGE 0xA02F
#define QT_OGLES2_COPY_IMAGE_WORDS 16

#endif
