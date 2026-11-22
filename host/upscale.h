// Upscaling inside an offscreen context's picture (experimental, 2026-11):
// minigl.library's glHint(GL_QUARKTEX_UPSCALE_HINT, method) has the host
// scale the rectangle of the current viewport up to the whole picture, with
// a spatial upscaler, in place. A game draws its 3D scene into a smaller
// viewport, asks for the scaling, then draws its 2D (HUD, text) at the full
// resolution over it (docs/upscale.md).
//
// Methods: Snapdragon Game Super Resolution 1 (SGSR, Qualcomm, BSD-3-Clause),
// AMD FidelityFX Super Resolution 1 (EASU in atyuwen's mobile form, and RCAS;
// MIT), and bilinear. Compatibility profile contexts only (MiniGL's).
#ifndef QUARKTEX_UPSCALE_H
#define QUARKTEX_UPSCALE_H

namespace present {
	struct Framebuffer;
}

namespace upscale {
	// glHint's mode values, as minigl.library passes them.
	enum Method {
		Off = 0,
		Bilinear = 1,
		Sgsr = 2,     // SGSR 1, one pass
		Fsr = 3,      // EASU, then RCAS
		Easu = 4,     // EASU alone
		Rcas = 5,     // RCAS alone (bilinear first if the rectangle is smaller)
		Methods = 6
	};

	// GL objects of a context's upscaler; all 0 until the first use.
	struct State {
		unsigned int programs[Methods];
		unsigned int vao, fbo, source, middle;
		int sourceWidth, sourceHeight, middleWidth, middleHeight;
		bool failed;   // the shaders did not build: the hint does nothing
		int loggedMethod, loggedWidth, loggedHeight; // the last logged
	};

	// Scales the current viewport's rectangle of f's picture up to the whole
	// picture with method; sharpness is RCAS's in hundredths of stops (0 the
	// sharpest, 200 soft). The context's state is left as it was. False if
	// nothing was done.
	bool run(State& s, const present::Framebuffer& f, int method, int sharpness);
	// With the context current.
	void destroy(State& s);
}

#endif
