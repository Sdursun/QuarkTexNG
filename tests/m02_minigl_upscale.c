/*
 * m02_minigl_upscale: QuarkTex NG's upscaling hint (gl/quarktex_upscale.h,
 * docs/upscale.md) through minigl.library. Each frame draws a 160 x 120
 * picture into the lower left quarter of the 320 x 240 window (left half
 * red, right half green, a grey square in the middle), asks for the
 * scaling, then draws a blue "HUD" square in the top right corner at the
 * full size. Read back: the red and green halves fill the whole picture,
 * the grey square sits in the middle at twice its size, the blue square is
 * where it was drawn. Once for each method; a frame without the hint first
 * (the picture stays in its corner).
 *
 * Built only when MiniGL's SDK headers are there (tests/Makefile).
 */
#include <libraries/minigl_dispatch.h>
#include <libraries/minigl.h>
#include <proto/exec.h>
#include <proto/Picasso96.h>
#include <intuition/intuition.h>
#include <stdio.h>
#include "../gl/quarktex_upscale.h"

struct Library *MiniGLBase;
struct Library *P96Base;
const MGLDispatchTable *MiniGLDispatch;

static const MGLDispatchTable *getDispatch(struct Library *base) {
	register struct Library *a6 __asm("a6") = base;
	register const MGLDispatchTable *d0 __asm("d0");
	__asm volatile ("jsr -30(a6)" : "=r" (d0) : "r" (a6) : "d1", "a0", "a1", "fp0", "fp1", "cc", "memory");
	return d0;
}

static int failures;

static void expect(const char *method, const char *what, int x, int y, int r, int g, int b, int tolerance) {
	GLubyte p[4];
	int ok;
	glReadPixels(x, y, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, p);
	ok = p[0] >= r - tolerance && p[0] <= r + tolerance && p[1] >= g - tolerance && p[1] <= g + tolerance
		&& p[2] >= b - tolerance && p[2] <= b + tolerance;
	if (!ok) ++failures;
	printf("m02: %s %s: %s at (%d, %d): (%d, %d, %d), expected (%d, %d, %d)\n", ok ? "PASS" : "FAIL", method, what, x, y,
		p[0], p[1], p[2], r, g, b);
}

static void expectShown(const char *what, int x, int y, int r, int g, int b) {
	struct Window *w = (struct Window *) mglGetWindowHandle();
	ULONG argb;
	int pr, pg, pb, ok;
	if (!P96Base || !w) {
		printf("m02: SKIP shown %s: no Picasso96 window\n", what);
		return;
	}
	argb = p96ReadPixel(w->RPort, (UWORD) (x + w->BorderLeft), (UWORD) (239 - y + w->BorderTop));
	pr = (argb >> 16) & 0xFF;
	pg = (argb >> 8) & 0xFF;
	pb = argb & 0xFF;
	ok = pr >= r - 8 && pr <= r + 8 && pg >= g - 8 && pg <= g + 8 && pb >= b - 8 && pb <= b + 8;
	if (!ok) ++failures;
	printf("m02: %s shown %s: (%d, %d, %d), expected (%d, %d, %d)\n", ok ? "PASS" : "FAIL", what, pr, pg, pb, r, g, b);
}

static void square(float x0, float y0, float x1, float y1) {
	glBegin(GL_QUADS);
	glVertex2f(x0, y0);
	glVertex2f(x1, y0);
	glVertex2f(x1, y1);
	glVertex2f(x0, y1);
	glEnd();
}

static void view(int width, int height) {
	glViewport(0, 0, width, height);
	glMatrixMode(GL_PROJECTION);
	glLoadIdentity();
	glOrtho(0, width, 0, height, -1, 1);
	glMatrixMode(GL_MODELVIEW);
	glLoadIdentity();
}

/* One frame; method 0: no hint. */
static void frame(int method) {
	mglLockDisplay();
	glClearColor(0, 0, 0, 1);
	glClear(GL_COLOR_BUFFER_BIT);
	view(160, 120);
	glColor4f(1, 0, 0, 1);
	square(0, 0, 80, 120);
	glColor4f(0, 1, 0, 1);
	square(80, 0, 160, 120);
	glColor4f(0.5f, 0.5f, 0.5f, 1);
	square(60, 40, 100, 80);
	if (method) glHint(GL_QUARKTEX_UPSCALE_HINT, method);
	view(320, 240);
	glColor4f(0, 0, 1, 1);
	square(300, 220, 320, 240);
}

static void check(const char *name, int method) {
	frame(method);
	/* Away from the edges, which every method blurs or sharpens. */
	expect(name, "red half", 40, 200, 255, 0, 0, 3);
	expect(name, "green half", 280, 40, 0, 255, 0, 3);
	expect(name, "grey square, scaled", 160, 120, 128, 128, 128, 4);
	expect(name, "grey square's right edge, scaled", 190, 120, 128, 128, 128, 4);
	expect(name, "HUD square", 310, 230, 0, 0, 255, 3);
	mglUnlockDisplay();
	mglSwitchDisplay();
}

int main(void) {
	static const struct { const char *name; int method; } methods[] = {
		{"bilinear", GL_QUARKTEX_UPSCALE_BILINEAR}, {"SGSR", GL_QUARKTEX_UPSCALE_SGSR},
		{"FSR", GL_QUARKTEX_UPSCALE_FSR}, {"EASU", GL_QUARKTEX_UPSCALE_EASU}, {"RCAS", GL_QUARKTEX_UPSCALE_RCAS}
	};
	unsigned i;

	MiniGLBase = OpenLibrary("minigl.library", MINIGL_VERSION);
	P96Base = OpenLibrary("Picasso96API.library", 2);
	if (!MiniGLBase) {
		printf("m02: FAIL no minigl.library\n");
		return 20;
	}
	MiniGLDispatch = getDispatch(MiniGLBase);
	if (!mglCreateContext(0, 0, 320, 240)) {
		printf("m02: FAIL no context\n");
		CloseLibrary(MiniGLBase);
		return 20;
	}
	glDisable(GL_DEPTH_TEST);
	glDisable(GL_CULL_FACE);
	glDisable(GL_TEXTURE_2D);

	/* Without the hint the small picture stays in its corner. */
	frame(0);
	expect("no hint", "red, in the corner", 40, 60, 255, 0, 0, 3);
	expect("no hint", "outside the corner", 240, 180, 0, 0, 0, 3);
	mglUnlockDisplay();
	mglSwitchDisplay();

	glHint(GL_QUARKTEX_UPSCALE_SHARPNESS_HINT, 20);
	for (i = 0; i < sizeof(methods) / sizeof(methods[0]); ++i) check(methods[i].name, methods[i].method);
	{
		GLenum error = glGetError();
		if (error) ++failures;
		printf("m02: %s glGetError: 0x%x\n", error ? "FAIL" : "PASS", (unsigned) error);
	}

	/* An SGSR frame as the display shows it. */
	frame(GL_QUARKTEX_UPSCALE_SGSR);
	mglUnlockDisplay();
	mglSwitchDisplay();
	glFinish();
	expectShown("red half", 40, 200, 255, 0, 0);
	expectShown("green half", 280, 40, 0, 255, 0);
	expectShown("HUD square", 310, 230, 0, 0, 255);

	printf("m02: %s, %d failures\n", failures ? "FAIL" : "PASS", failures);
	mglDeleteContext();
	CloseLibrary(MiniGLBase);
	if (P96Base) CloseLibrary(P96Base);
	return failures ? 5 : 0;
}
