#ifndef UAE_GL
#define UAE_GL

typedef unsigned int GLenum;
typedef unsigned char GLboolean;
typedef unsigned int GLbitfield;
typedef signed char GLbyte;
typedef short GLshort;
typedef int GLint;
typedef int GLsizei;
typedef unsigned char GLubyte;
typedef unsigned short GLushort;
typedef unsigned int GLuint;
typedef float GLfloat;
typedef float GLclampf;
typedef double GLdouble;
typedef double GLclampd;
typedef void GLvoid;
typedef char GLchar; /* GLES2 shader/program names and text (ogles2.library) */

#include <exec/libraries.h>

void glInit(void);
void glExit(void);
/* Host contexts. createContext returns the new context's id (0 on failure)
 * and selects it. flags: QT_CONTEXT_CORE for an OpenGL 3.3 core profile
 * context (Warp3D, drawn by the host's emulation), 0 for a compatibility
 * one (agl, which passes OpenGL 1.1 calls on). Commands go to the selected
 * context, as do moveWindow, swapBuffers and freeContext (which leaves none
 * selected); selectContext flushes the buffer when it switches. */
ULONG createContext(int left, int top, int width, int height, int flags);
/* The same, for a QT_CONTEXT_CORE context that shares the objects (textures,
 * buffers, shaders, programs, renderbuffers) of the core context share
 * (ogles2.library's OGLES2_CCT_SHARE_WITH). A host library older than
 * that makes the context without sharing. */
ULONG createSharedContext(int left, int top, int width, int height, int flags, ULONG share);
#define QT_CONTEXT_CORE 1
/* An OpenGL compatibility context as OpenGL makes it: no QuarkTex 0.53 model
 * view matrix, and a 24-bit depth buffer (minigl.library). */
#define QT_CONTEXT_PLAIN 2
/* The context draws into a picture of its own (width x height) that
 * swapBuffersTo writes into Amiga display memory, where the emulator shows it
 * like any other graphics, in a window or fullscreen; the host window stays
 * hidden. moveWindow gives the picture a new size. */
#define QT_CONTEXT_OFFSCREEN 4
void selectContext(ULONG id);
/* selectContext for a call that names its context (ogles2.library's dispatch
 * table): a compare when it is the calling task's selected one already. */
void useContext(ULONG id);
void moveWindow(int left, int top, int width, int height);
void freeContext(void);
void swapBuffers(void);
/* Where swapBuffersTo writes the picture: a bitmap of a Picasso96 RGBFormat
 * (RGBFB_R8G8B8 to RGBFB_B5G5R5PC) at address, and the rectangle in it. */
typedef struct {
	ULONG address, bytesPerRow, format, bitmapWidth, bitmapHeight;
	LONG left, top, width, height;
} QtTarget;
void swapBuffersTo(const QtTarget *target);
/* The host writes an offscreen picture as soon as the GPU has finished it,
 * between the next frame's commands; finishFrame has it written now (before
 * waiting for input, when no commands would follow). */
void finishFrame(void);
/* Whether the host can write frames into the bitmap: Picasso96's, of a format
 * RGBFB_R8G8B8 to RGBFB_B5G5R5PC (host/present.h). */
struct BitMap;
struct Layer;
int presentable(struct BitMap *bitmap);
/* The bitmap's size in pixels (graphics.library's BMA_WIDTH/BMA_HEIGHT). */
void bitmapSize(struct BitMap *bitmap, LONG *width, LONG *height);
/* Has the host write the frame into the rectangle of the bitmap, which it
 * locks, and the layer (if any) drawing there. wait: it is written before
 * presentInto returns (else as soon as the GPU has it, see finishFrame), for
 * applications that may stop drawing after any frame (agl, Warp3D). */
void presentInto(struct BitMap *bitmap, struct Layer *layer, LONG left, LONG top, LONG width, LONG height, int wait);
/* Locks the layer (if any) and the bitmap as presentInto does and calls
 * write with the target for the rectangle while they are locked (NULL if
 * the bitmap could not be locked); returns what write returns. */
ULONG withTarget(struct BitMap *bitmap, struct Layer *layer, LONG left, LONG top, LONG width, LONG height,
	ULONG (*write)(const QtTarget *target, void *data), void *data);
void logString(char* c);
/* 0 if the FPU does not compute with 80-bit extended precision (an emulator
 * set to 64 bits): glInit logs a warning. */
extern int qt_fpu_extended;

/* Command buffer (gl/gl.c). qt_reserve returns room for words 32-bit words;
 * qt_flush executes the buffer on the host and returns the last result. */
ULONG *qt_reserve(ULONG words);
ULONG qt_flush(void);
/* Two pointers kept per task, for the library's own use (several programs
 * may use a library at once; docs/multitasking.md). Freed with FreeVec when
 * the task frees its last context: [1] must be AllocVec'd or NULL. */
APTR *qt_taskData(void);
/* Whether the task still runs (is ready or waiting). */
struct Task;
int qt_alive(struct Task *task);

#include "gldefines.h"
#include "gldeclarations.auto.h"

extern long memoffset;
extern char *bp, b;
extern int i;

#define LOG /*												\
	logString((char*) (memoffset + (int)(__FILE__)));	\
	logString((char*) (memoffset + (int)(": ")));		\
	logString((char*) (memoffset + (int)(__FUNC__)));	\
	logString((char*) (memoffset + (int)("\n")))*/

/* Byte order of count 16-, 32- or 64-bit elements, in place. The element size
 * comes from the macro, not from the pointer type, so void pointers work too
 * (0.53 stepped through those one byte at a time). Bytes through char, which
 * may alias any type. The counter and the byte are the macro's own: until
 * 1.2 they were the library's globals i, bp and b, shared by every program
 * using it at once, so a task switch in the middle could leave another
 * program's array half turned or turned twice. */
#define QT_SWAP_BYTES(array, count, size)						do {													long qt_n_ = (long) (count), qt_k_;					char *qt_p_ = (char*) (array);						for (; qt_n_ > 0; --qt_n_, qt_p_ += (size)) {				for (qt_k_ = 0; qt_k_ < (size) / 2; ++qt_k_) {					char qt_b_ = qt_p_[qt_k_];								qt_p_[qt_k_] = qt_p_[(size) - 1 - qt_k_];					qt_p_[(size) - 1 - qt_k_] = qt_b_;					}											}											} while (0)

#define SWAP16(array, count) QT_SWAP_BYTES(array, count, 2)
#define SWAP32(array, count) QT_SWAP_BYTES(array, count, 4)
#define SWAP64(array, count) QT_SWAP_BYTES(array, count, 8)

//#define PUSHREGS
//#define POPREGS
//#define PUSHREGS __asm("movem.l a2-a6/d2-d7,-(a7)"); __asm("fmovem.x fp0-fp7,-(a7)")
//#define POPREGS __asm("fmovem.x (a7)+,fp0-fp7"); __asm("movem.l (a7)+,a2-a6/d2-d7")
//#define PUSHREGS __asm("movem.l a2-a6/d2-d7,-(a7)")
//#define POPREGS __asm("movem.l (a7)+,a2-a6/d2-d7")

#endif