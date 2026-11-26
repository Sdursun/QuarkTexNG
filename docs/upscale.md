# Upscaling inside a MiniGL picture (2026-11)

A program that draws with minigl.library (or agl.library) can have its 3D
scene drawn at a lower resolution and scaled up on the PC's GPU, with its
2D (HUD, text) drawn over it at the full size:

```c
#include "quarktex_upscale.h"   /* gl/quarktex_upscale.h */

glViewport(0, 0, width / 2, height / 2);   /* the scene, smaller */
/* ... draw the 3D scene ... */
glHint(GL_QUARKTEX_UPSCALE_HINT, GL_QUARKTEX_UPSCALE_SGSR);
glViewport(0, 0, width, height);           /* then the 2D at full size */
/* ... draw the HUD ... */
mglSwitchDisplay();
```

The hint does its work at once, each time it is given: the current
viewport's rectangle (clipped to the picture) is scaled up to the whole
picture, in place. The program's OpenGL state is left as it was.

| mode | method |
|---|---|
| `GL_QUARKTEX_UPSCALE_BILINEAR` (1) | plain bilinear |
| `GL_QUARKTEX_UPSCALE_SGSR` (2) | Snapdragon Game Super Resolution 1 (Qualcomm, BSD-3-Clause), one pass |
| `GL_QUARKTEX_UPSCALE_FSR` (3) | AMD FidelityFX Super Resolution 1: EASU (atyuwen's mobile form with AMD's deringing, MIT), then RCAS (MIT) |
| `GL_QUARKTEX_UPSCALE_EASU` (4) | EASU alone |
| `GL_QUARKTEX_UPSCALE_RCAS` (5) | bilinear, then RCAS |

`glHint(GL_QUARKTEX_UPSCALE_SHARPNESS_HINT, n)` sets RCAS's sharpness in
hundredths of stops (0 the sharpest; default 20; 200 soft), kept per
context.

The shaders are the ones VulkanV3D's pisgsr/pifsr libraries and its
server use on the Pi 4, written here in GLSL 4.00 for the host's
compatibility contexts.

## Where it works

- Offscreen contexts with a compatibility profile: minigl.library's and
  agl.library's (its glHint passes the hint on unchanged), both tested.
  Warp3D (core profile) and ogles2/ogles3 ignore it.
- QuarkTex NG 1.2 and later. Older DLLs pass the hint to OpenGL, which
  answers GL_INVALID_ENUM; older minigl.library builds drop it ("skipped a
  call with an unknown constant" in the log). The picture then stays small
  in its corner: a program should give the hint only where GL_RENDERER
  names QuarkTex NG.
- On PiStorm's minigl.library the hint is unknown as well. The pisgsr and
  pifsr libraries of VulkanV3D do the same job there for programs that
  draw their pictures themselves.

## How

host/upscale.cpp: the rectangle is copied (glBlitFramebuffer) into a
texture of its size; one pass (a triangle over the target, a vertex array
object of its own, no attributes) draws the scaled picture over the whole
framebuffer object of the context, or two for FSR (EASU into a texture of
the full size, RCAS from it). The state is saved with glPushAttrib and,
for what that leaves out (program, vertex array object, framebuffer
bindings, unpack buffer, sampler), by hand. host/gldecode.cpp takes the
hint before OpenGL sees it; minigl.library passes its two targets through
unchanged (its other hints are translated as before).

The first build of the shaders left its last program current, and the
saved program was read after it: from then on MiniGL's fixed-function
drawing went through the upscaler's shader and drew black. The build now
puts the program back.

## Test

`tests/m02_minigl_upscale`: a 160 x 120 picture in the corner of a
320 x 240 window, scaled with each method, a HUD square drawn after it;
read back with glReadPixels and from the display. 32 checks.
`tests/a07_agl_upscale`: the same picture and checks through agl.library
(28 checks, and the frames shown are SGSR's); passes in WinUAE with
QuarkTex NG 1.2.
