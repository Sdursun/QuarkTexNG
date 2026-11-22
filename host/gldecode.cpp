// Executes the OpenGL command buffer written by the 68k side. The dispatch is
// generated (gldecode.auto.inc); the functions that need the Amiga addresses of
// their buffers later are implemented here.
//
// The unit test (tests/host) includes this file with QT_TEST defined and
// QT_GL pointing to recording stubs.
#ifndef QT_TEST
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <GL/gl.h>
#define QT_GL(name) gl##name
#endif
#include <cstdio>
#include <cstdlib>
#include "gldecode.h"
#include "w3dcmd.h"
#include "mglcmd.h"
#include "oglescmd.h"
#include "quarktex_upscale.h"

namespace {
	int32_t qt_bad_command(const Command& c) {
		char message[96];
		snprintf(message, sizeof(message), "Bad command: opcode %u, %u words",
			static_cast<unsigned>(c.u(0) >> 16), static_cast<unsigned>(c.words));
		qt_report(message);
		return 0;
	}

	// Amiga addresses of the buffers OpenGL keeps pointers to.
	enum {
		VertexArray, NormalArray, ColorArray, IndexArray, TexCoordArray, EdgeFlagArray,
		FeedbackBuffer, SelectionBuffer, Buffers
	};
	uint32_t addresses[Buffers];

	int32_t qt_manual_VertexPointer(const Command& c) {
		addresses[VertexArray] = c.u(4);
		QT_GL(VertexPointer)((GLint) (int32_t) c.u(1), (GLenum) c.u(2), (GLsizei) (int32_t) c.u(3), c.p(4));
		return 0;
	}

	int32_t qt_manual_NormalPointer(const Command& c) {
		addresses[NormalArray] = c.u(3);
		QT_GL(NormalPointer)((GLenum) c.u(1), (GLsizei) (int32_t) c.u(2), c.p(3));
		return 0;
	}

	int32_t qt_manual_ColorPointer(const Command& c) {
		addresses[ColorArray] = c.u(4);
		QT_GL(ColorPointer)((GLint) (int32_t) c.u(1), (GLenum) c.u(2), (GLsizei) (int32_t) c.u(3), c.p(4));
		return 0;
	}

	int32_t qt_manual_IndexPointer(const Command& c) {
		addresses[IndexArray] = c.u(3);
		QT_GL(IndexPointer)((GLenum) c.u(1), (GLsizei) (int32_t) c.u(2), c.p(3));
		return 0;
	}

	int32_t qt_manual_TexCoordPointer(const Command& c) {
		addresses[TexCoordArray] = c.u(4);
		QT_GL(TexCoordPointer)((GLint) (int32_t) c.u(1), (GLenum) c.u(2), (GLsizei) (int32_t) c.u(3), c.p(4));
		return 0;
	}

	int32_t qt_manual_EdgeFlagPointer(const Command& c) {
		addresses[EdgeFlagArray] = c.u(2);
		QT_GL(EdgeFlagPointer)((GLsizei) (int32_t) c.u(1), c.p(2));
		return 0;
	}

	// Sets several arrays inside one block. GetPointerv answers with the start
	// of the block for each of them; the offsets inside it are not tracked.
	int32_t qt_manual_InterleavedArrays(const Command& c) {
		addresses[VertexArray] = addresses[NormalArray] = addresses[ColorArray] = addresses[TexCoordArray] = c.u(3);
		QT_GL(InterleavedArrays)((GLenum) c.u(1), (GLsizei) (int32_t) c.u(2), c.p(3));
		return 0;
	}

	int32_t qt_manual_FeedbackBuffer(const Command& c) {
		addresses[FeedbackBuffer] = c.u(3);
		QT_GL(FeedbackBuffer)((GLsizei) (int32_t) c.u(1), (GLenum) c.u(2), c.p(3));
		return 0;
	}

	int32_t qt_manual_SelectBuffer(const Command& c) {
		addresses[SelectionBuffer] = c.u(2);
		QT_GL(SelectBuffer)((GLsizei) (int32_t) c.u(1), c.p(2));
		return 0;
	}

	// OpenGL would return host pointers. Write the Amiga address instead, as
	// a little-endian word like every other result (agl.library swaps it).
	int32_t qt_manual_GetPointerv(const Command& c) {
		uint32_t address = 0;
		switch (c.u(1)) {
		case GL_VERTEX_ARRAY_POINTER: address = addresses[VertexArray]; break;
		case GL_NORMAL_ARRAY_POINTER: address = addresses[NormalArray]; break;
		case GL_COLOR_ARRAY_POINTER: address = addresses[ColorArray]; break;
		case GL_INDEX_ARRAY_POINTER: address = addresses[IndexArray]; break;
		case GL_TEXTURE_COORD_ARRAY_POINTER: address = addresses[TexCoordArray]; break;
		case GL_EDGE_FLAG_ARRAY_POINTER: address = addresses[EdgeFlagArray]; break;
		case GL_FEEDBACK_BUFFER_POINTER: address = addresses[FeedbackBuffer]; break;
		case GL_SELECTION_BUFFER_POINTER: address = addresses[SelectionBuffer]; break;
		}
		uint8_t* params = c.p(2);
		if (params) memcpy(params, &address, 4);
		return 0;
	}

	// A host pointer means nothing on the Amiga side; agl.library answers
	// glGetString itself.
	int32_t qt_manual_GetString(const Command&) {
		return 0;
	}

	// An offscreen context (QT_CONTEXT_OFFSCREEN) draws into a framebuffer
	// object, which has no front or back buffer: those names become its
	// colour buffer, as the application means them.
	GLenum colourBuffer(GLenum mode, GLenum binding) {
		GLint framebuffer = 0;
		switch (mode) {
		case GL_FRONT: case GL_BACK: case GL_FRONT_AND_BACK: case GL_LEFT: case GL_FRONT_LEFT: case GL_BACK_LEFT:
			QT_GL(GetIntegerv)(binding, &framebuffer);
			if (framebuffer) return 0x8CE0; // GL_COLOR_ATTACHMENT0
		}
		return mode;
	}

	int32_t qt_manual_DrawBuffer(const Command& c) {
		QT_GL(DrawBuffer)(colourBuffer(c.u(1), 0x8CA6 /* GL_DRAW_FRAMEBUFFER_BINDING */));
		return 0;
	}

	int32_t qt_manual_ReadBuffer(const Command& c) {
		QT_GL(ReadBuffer)(colourBuffer(c.u(1), 0x8CAA /* GL_READ_FRAMEBUFFER_BINDING */));
		return 0;
	}
}

int32_t qt_decode(const uint8_t* buffer, uint32_t bytes, QtResolver resolve) {
	int32_t result = 0;
	uint32_t offset = 0;
	while (offset + 4 <= bytes) {
		Command c = {buffer + offset, 0, resolve};
		uint32_t header = c.u(0);
		c.words = header & 0xFFFF;
		if (c.words == 0 || offset + 4 * c.words > bytes) return qt_bad_command(c);
		result = 0;
		uint32_t opcode = header >> 16;
		if (opcode < QT_W3D_FIRST || opcode >= QT_MGL_FIRST) qt_w3d_sync();
		// CopyTexImage1D/2D, CopyTexSubImage1D/2D, ReadPixels (gl/glFuncs.txt)
		if ((opcode >= 54 && opcode <= 57) || opcode == 238) qt_ogles2_msaa_resolve();
		else if (opcode == 11 && c.words == 2) qt_ogles2_msaa_clear(c.u(1)); // Clear
		// The upscaling hint is QuarkTex NG's own: it never reaches OpenGL.
		if (opcode == 129 && c.words == 3
				&& (c.u(1) == GL_QUARKTEX_UPSCALE_HINT || c.u(1) == GL_QUARKTEX_UPSCALE_SHARPNESS_HINT)) {
			qt_upscale_hint(c.u(1), c.u(2));
			offset += 4 * c.words;
			continue;
		}
		switch (opcode) {
#include "gldecode.auto.inc"
		default:
			if (opcode >= QT_OGLES2_FIRST) {
				if (!qt_ogles2_decode(c, result)) return qt_bad_command(c);
			} else if (opcode >= QT_MGL_FIRST) {
				if (!qt_mgl_decode(c, result)) return qt_bad_command(c);
			} else if (opcode < QT_W3D_FIRST || !qt_w3d_decode(c, result)) return qt_bad_command(c);
			break;
		}
		// Tracing (QUARKTEX_TRACE_FRAME): every OpenGL and minigl command of
		// the frame (opcode = line in gl/glFuncs.txt, or gl/mglcmd.h) with its
		// first arguments in hex; Warp3D's are traced in host/w3d.cpp.
		if (qt_w3d_trace_all && (opcode < QT_W3D_FIRST || opcode >= QT_MGL_FIRST)) {
			char line[160];
			int n = snprintf(line, sizeof(line), "GL %X:", opcode);
			for (uint32_t i = 1; i < c.words && i <= 8 && n > 0 && n < static_cast<int>(sizeof(line)) - 12; ++i)
				n += snprintf(line + n, sizeof(line) - n, " %X", c.u(i));
			qt_report(line);
		}
		// Which OpenGL command an error comes from, with its first arguments.
		// Not between glBegin (5) and glEnd (75), where glGetError is an error
		// itself.
		// QUARKTEX_CHECK_ERRORS: after every OpenGL, minigl and ogles2/ogles3
		// command, in every frame.
		static bool insideBegin = false;
		static int checkErrors = -1;
#ifndef QT_TEST
		if (checkErrors < 0) checkErrors = getenv("QUARKTEX_CHECK_ERRORS") ? 1 : 0;
#else
		checkErrors = 0;
#endif
		bool check = qt_w3d_trace_all || checkErrors;
		if (check && (header >> 16) == 5) insideBegin = true;
		else if ((header >> 16) == 75) insideBegin = false;
		if (check && !insideBegin && ((header >> 16) < QT_W3D_FIRST || (header >> 16) >= QT_MGL_FIRST)) {
			GLenum error = QT_GL(GetError)();
			if (error) {
				char line[120];
				snprintf(line, sizeof(line), "GL error 0x%X after opcode %u: %X %X %X", error, header >> 16,
					c.words > 1 ? c.u(1) : 0, c.words > 2 ? c.u(2) : 0, c.words > 3 ? c.u(3) : 0);
				qt_report(line);
			}
		}
		offset += 4 * c.words;
	}
	return result;
}
