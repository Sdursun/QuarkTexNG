/*
 * a07_agl_upscale: QuarkTex NG's upscaling hint (gl/quarktex_upscale.h,
 * docs/upscale.md) through agl.library, as m02 does it through
 * minigl.library. A 160 x 120 picture is drawn into the lower left quarter
 * of the 320 x 240 window (left half red, right half green, a grey square
 * in the middle), the hint scales it to the whole picture, then a blue
 * "HUD" square is drawn in the top right corner at the full size. Read
 * back with glReadPixels: without the hint the picture stays in its
 * corner; with each method the halves fill the picture, the grey square
 * sits in the middle at twice its size, the HUD square where it was drawn.
 * The frames shown are SGSR's.
 */
#include <stdio.h>
#include "agl_common.h"
#include "../gl/quarktex_upscale.h"

const char test_name[] = "a07_agl_upscale";

static void expect(const char *method, const char *what, int x, int y, int r, int g, int b, int tolerance) {
	GLubyte p[4];
	char line[96];
	int ok;
	glReadPixels(x, y, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, p);
	ok = p[0] >= r - tolerance && p[0] <= r + tolerance && p[1] >= g - tolerance && p[1] <= g + tolerance &&
		p[2] >= b - tolerance && p[2] <= b + tolerance;
	printf("a07: %s %s: %s at (%d, %d): (%d, %d, %d), expected (%d, %d, %d)\n", ok ? "PASS" : "FAIL", method, what, x, y,
		p[0], p[1], p[2], r, g, b);
	if (!ok) {
		sprintf(line, "%s: %s", method, what);
		fail(line, 0);
	}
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

/* One picture; method 0: no hint. */
static void picture(int method) {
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
	view(WIDTH, HEIGHT);
	glColor4f(0, 0, 1, 1);
	square(300, 220, 320, 240);
}

int test_setup(void) {
	glDisable(GL_DEPTH_TEST);
	glDisable(GL_CULL_FACE);
	glDisable(GL_TEXTURE_2D);
	glHint(GL_QUARKTEX_UPSCALE_SHARPNESS_HINT, 20);
	return 0;
}

void test_draw(int frame) {
	static const struct { const char *name; int method; } methods[] = {
		{"bilinear", GL_QUARKTEX_UPSCALE_BILINEAR}, {"SGSR", GL_QUARKTEX_UPSCALE_SGSR},
		{"FSR", GL_QUARKTEX_UPSCALE_FSR}, {"EASU", GL_QUARKTEX_UPSCALE_EASU}, {"RCAS", GL_QUARKTEX_UPSCALE_RCAS}
	};
	unsigned i;
	if (frame == 0) {
		picture(0);
		expect("no hint", "red, in the corner", 40, 60, 255, 0, 0, 3);
		expect("no hint", "outside the corner", 240, 180, 0, 0, 0, 3);
		for (i = 0; i < sizeof(methods) / sizeof(methods[0]); ++i) {
			picture(methods[i].method);
			/* Away from the edges, which every method blurs or sharpens. */
			expect(methods[i].name, "red half", 40, 200, 255, 0, 0, 3);
			expect(methods[i].name, "green half", 280, 40, 0, 255, 0, 3);
			expect(methods[i].name, "grey square, scaled", 160, 120, 128, 128, 128, 4);
			expect(methods[i].name, "grey square's right edge, scaled", 190, 120, 128, 128, 128, 4);
			expect(methods[i].name, "HUD square", 310, 230, 0, 0, 255, 3);
		}
		{
			GLenum error = glGetError();
			printf("a07: %s glGetError: 0x%x\n", error ? "FAIL" : "PASS", (unsigned) error);
			if (error) fail("glGetError", error);
		}
	}
	/* What the frames show (report_shown, and a capturing host): SGSR's. */
	picture(GL_QUARKTEX_UPSCALE_SGSR);
}

void test_cleanup(void) {
}
