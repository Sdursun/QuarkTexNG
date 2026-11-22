/*
 * Warp3D commands in the command buffer (docs/phase4-warp3d-on-host.md).
 * Shared by Warp3D.library (68k) and the host library (host/w3d.cpp).
 *
 * The header word is (opcode << 16) | word count, as for the OpenGL commands
 * in gl/glgen.cpp; Warp3D opcodes start at QT_W3D_FIRST. Arguments are 32-bit
 * big-endian words, floats as their bit patterns, addresses are Amiga
 * addresses. Enumerations are Warp3D values; the host maps them to OpenGL.
 */
#ifndef QUARKTEX_W3DCMD_H
#define QUARKTEX_W3DCMD_H

#define QT_W3D_FIRST 0x8000

/* Initial OpenGL state of a new context. No arguments. */
#define QT_W3D_INIT_CONTEXT 0x8000

/*
 * Drawing: DRAW_BEGIN, one or more VERTICES, DRAW_END.
 * DRAW_BEGIN: OpenGL primitive, context->state, texture used (0/1), its
 *   OpenGL name, width and height.
 * VERTICES: count, then count W3D_Vertex structures copied as they are
 *   (16 words each, QT_W3D_VERTEX_WORDS).
 */
#define QT_W3D_DRAW_BEGIN 0x8001
#define QT_W3D_VERTICES 0x8002
#define QT_W3D_DRAW_END 0x8003
#define QT_W3D_VERTEX_WORDS 16
#define QT_W3D_MAX_VERTICES 256 /* per VERTICES or DRAW command */

/*
 * The same in one command for up to QT_W3D_MAX_VERTICES vertices: the six
 * DRAW_BEGIN arguments, the count, the vertices.
 */
#define QT_W3D_DRAW 0x800F

/* W3D_SetState: state bit, W3D_ENABLE or W3D_DISABLE. */
#define QT_W3D_SET_STATE 0x8004
/* W3D_SetBlendMode: source and destination factor. */
#define QT_W3D_BLEND_MODE 0x8005
/* W3D_SetAlphaMode: mode, reference value (float). */
#define QT_W3D_ALPHA_MODE 0x8006
/* W3D_SetFogParams: mode, start, end, density, colour r, g, b (floats). */
#define QT_W3D_FOG 0x8007
/* W3D_SetZCompareMode: mode. */
#define QT_W3D_Z_COMPARE 0x8008
/* W3D_SetLogicOp: operation. */
#define QT_W3D_LOGIC_OP 0x8009
/* W3D_SetColorMask: red, green, blue, alpha (booleans). */
#define QT_W3D_COLOR_MASK 0x800A
/* W3D_SetCurrentColor: r, g, b, a (floats). */
#define QT_W3D_CURRENT_COLOR 0x800B
/* W3D_SetScissor: x, y (OpenGL, from the bottom), width, height. */
#define QT_W3D_SCISSOR 0x800C
/* W3D_ClearDrawRegion: colour (ARGB), fullscreen (0/1), width, height. */
#define QT_W3D_CLEAR 0x800D
/* W3D_ClearZBuffer. No arguments. */
#define QT_W3D_CLEAR_Z 0x800E

/*
 * Textures. The host creates the OpenGL texture and returns its name, which
 * Warp3D.library keeps in its Texture structure and passes back in the
 * other commands (and in DRAW). Filter and wrap modes are passed as the
 * OpenGL values Texture.c has always stored.
 */
/* W3D_AllocTexObj, synchronous: format (W3D_*), width, height, image, palette
 * (256 ARGB words for W3D_CHUNKY, or 0). Returns the OpenGL name. */
#define QT_W3D_TEX_ALLOC 0x8010
/* W3D_FreeTexObj: name. */
#define QT_W3D_TEX_FREE 0x8011
/* W3D_SetFilter: name, min filter, mag filter (OpenGL). */
#define QT_W3D_TEX_FILTER 0x8012
/* W3D_SetTexEnv: name, environment (W3D_REPLACE...), colour r, g, b, a. */
#define QT_W3D_TEX_ENV 0x8013
/* W3D_SetWrapMode: name, s mode, t mode (OpenGL, 0 = unchanged), border
 * colour r, g, b, a. */
#define QT_W3D_TEX_WRAP 0x8014
/* W3D_UpdateTexImage/UpdateTexSubImage, synchronous: name, format (W3D_*),
 * x, y, width, height, image of the rectangle, bytes per row of that image
 * (0: packed rows), palette (0: the texture's last one). */
#define QT_W3D_TEX_UPDATE 0x8015

/*
 * W3D_DrawArray/W3D_DrawElements, synchronous because the host reads the
 * application's arrays: primitive (W3D_PRIMITIVE_*), context->state,
 * texture used (0/1), its OpenGL name, width, height; vertex pointer,
 * stride, mode; colour pointer, stride, mode | format; texture coordinate
 * pointer, stride, v offset, w offset, flags; index type (W3D_INDEX_* or
 * QT_W3D_NO_INDEX), index pointer, first vertex, count.
 */
#define QT_W3D_DRAW_ARRAY 0x8016
#define QT_W3D_NO_INDEX 0xFFFFFFFF

/* Sent before W3D_DrawPoint and before W3D_DrawLine/LineStrip/LineLoop:
 * W3D_Point.pointsize, W3D_Line(s).linewidth (float, pixels). */
#define QT_W3D_POINT_SIZE 0x8017
#define QT_W3D_LINE_WIDTH 0x8018

/*
 * The z-buffer, synchronous (the host reads or fills the application's
 * array). Depth values are Warp3D z as W3D_Double.
 * READ_Z: x, y (OpenGL, from the bottom), count, address of count doubles.
 * WRITE_Z: x, y (Warp3D, from the top), count, address of count doubles,
 *   mask (count bytes, nonzero = write; 0 = write all).
 */
#define QT_W3D_READ_Z 0x8019
#define QT_W3D_WRITE_Z 0x801A
#define QT_W3D_MAX_DEPTH_SPAN 65536

/*
 * The stencil buffer (8 bits).
 * STENCIL_FUNC: function (W3D_ST_NEVER...), reference value, mask.
 * STENCIL_OP: sfail, dpfail, dppass (W3D_ST_KEEP...).
 * STENCIL_MASK: write mask.
 * STENCIL_CLEAR: value.
 * READ_STENCIL, synchronous: x, y (OpenGL, from the bottom), count, address
 *   of count ULONGs.
 * WRITE_STENCIL, synchronous: x, y (Warp3D, from the top), width, height,
 *   bytes per value (1, 2 or 4), address of the values (rows packed), mask
 *   (width bytes for a single row, nonzero = write; 0 = write all).
 */
#define QT_W3D_STENCIL_FUNC 0x801B
#define QT_W3D_STENCIL_OP 0x801C
#define QT_W3D_STENCIL_MASK 0x801D
#define QT_W3D_STENCIL_CLEAR 0x801E
#define QT_W3D_READ_STENCIL 0x801F
#define QT_W3D_WRITE_STENCIL 0x8020
#define QT_W3D_MAX_STENCIL_PIXELS 4194304

/* W3D_SetChromaTestBounds: texture name, lower and upper bound (0xAARRGGBB,
 * alpha ignored), mode (W3D_CHROMATEST_NONE...). */
#define QT_W3D_CHROMA 0x8021

/* An application writing into the draw region itself through
 * W3D_Context.drawmem (FreeSpace's 2D screens), synchronous (the bitmap is
 * locked; Warp3D.library/Hardware.c): mode (SYNC_OUT at W3D_LockHardware:
 * the frame goes into the bitmap and the host keeps the bytes written;
 * SYNC_IN at W3D_UnLockHardware and before a run of drawing: the pixels
 * changed since go over the frame; SYNC_ALL: all of them, for a bitmap
 * the frame was not in step with); the QtTarget words address, bytes per
 * row, Picasso96 RGBFormat, bitmap width and height, left, top, width,
 * height of the rectangle (the frame's top-left corner); the frame's
 * height. A host before 1.2 logs it as a bad command and draws as
 * before. */
#define QT_W3D_SYNC 0x8022
#define QT_W3D_SYNC_OUT 0
#define QT_W3D_SYNC_IN 1
#define QT_W3D_SYNC_ALL 2

#endif
