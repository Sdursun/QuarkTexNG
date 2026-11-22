/*
 * QuarkTex NG's upscaling hint (docs/upscale.md), for programs drawing with
 * minigl.library (or agl.library) into a window or screen.
 *
 * A program draws its 3D scene into a smaller viewport, then calls
 *
 *     glHint(GL_QUARKTEX_UPSCALE_HINT, GL_QUARKTEX_UPSCALE_SGSR);
 *
 * and the host scales the current viewport's rectangle up to the whole
 * picture, in place, on the PC's GPU; then the program sets the full
 * viewport and draws its 2D (HUD, text) over it. The hint does its work at
 * once, each time it is given: once a frame. With an older QuarkTex or on
 * other hardware it is an unknown hint (GL_INVALID_ENUM at most) and the
 * picture stays small in its corner, so a program should ask for it only
 * where QuarkTex NG 1.2 or later runs (GL_RENDERER "QuarkTex NG").
 *
 * GL_QUARKTEX_UPSCALE_SHARPNESS_HINT sets RCAS's sharpness for the methods
 * that use it, in hundredths of stops: 0 the sharpest (default 20), 200 soft.
 */
#ifndef QUARKTEX_UPSCALE_H_AMIGA
#define QUARKTEX_UPSCALE_H_AMIGA

#define GL_QUARKTEX_UPSCALE_HINT           0x51F0
#define GL_QUARKTEX_UPSCALE_SHARPNESS_HINT 0x51F1

#define GL_QUARKTEX_UPSCALE_BILINEAR 1 /* plain bilinear */
#define GL_QUARKTEX_UPSCALE_SGSR     2 /* Snapdragon Game Super Resolution 1 */
#define GL_QUARKTEX_UPSCALE_FSR      3 /* AMD FSR 1: EASU, then RCAS */
#define GL_QUARKTEX_UPSCALE_EASU     4 /* FSR 1's EASU alone */
#define GL_QUARKTEX_UPSCALE_RCAS     5 /* bilinear, then RCAS */

#endif
