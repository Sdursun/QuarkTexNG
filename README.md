# QuarkTex NG

**Hardware-accelerated 3D for AmigaOS in WinUAE.** 3D programs in the
emulated Amiga draw with the PC's graphics card through OpenGL, instead of
the emulated CPU drawing every pixel in software. Games and demos run
unchanged: they open the same libraries as on a real Amiga.

**[Download 1.2](https://github.com/Sdursun/QuarkTexNG/releases/latest)** ·
[Installation](#installation) · [WinUAE settings](#winuae-settings) ·
[What's new](#whats-new-in-12)

## What it offers

| Library | API | Host |
| --- | --- | --- |
| `Warp3D.library` | Warp3D 4 | drawn on the PC in batches, OpenGL core profile |
| `agl.library` | StormMESA (OpenGL) | OpenGL |
| `minigl.library` 30.0 | MiniGL shared library interface (29 and 30 SDK) | OpenGL |
| `ogles2.library` 1.4 | OpenGL ES 2.0, the PiStorm ogles2 SDK's interface | OpenGL 3.3 or newer |
| `ogles3.library` 1.3 | OpenGL ES 3.0 and 3.1 with ES 3.2's features as extensions, the PiStorm ogles3 1.1 SDK's interface | OpenGL 4.3 |

- **32-bit and 64-bit WinUAE**, through its native code interface.
- **Window, full window and fullscreen**: frames are written into the
  Amiga's RTG display memory, so WinUAE scales, filters and records them
  like any other Amiga graphics.
- **Several 3D programs at once**, each in its own window
  ([docs/multitasking.md](docs/multitasking.md)). Windows in front of a 3D
  window stay as they are.
- **Fast**: commands go to the PC in batches, vertex data stays there, and
  a finished frame is shown without waiting for the graphics card.
- **Extras of the PC's card**: multisampling, anisotropic filtering, S3TC,
  ETC2 and ASTC textures, and upscaling with SGSR 1 or FSR 1 for MiniGL and
  StormMESA programs that ask for it ([docs/upscale.md](docs/upscale.md)).

## Requirements

- Windows with a graphics card and driver for OpenGL 4.3. With 3.3 only,
  everything but OpenGL ES 3.1 runs; `QuarkTexNGCheck.exe` tells.
- WinUAE, 32-bit or 64-bit (tested with 6.0.3 and the 6.x public betas).
- AmigaOS 3.x with an RTG board (uaegfx) and Picasso96, a 68020 or better
  with FPU (68040/68060 recommended).

## Installation

1. Run `QuarkTexNGCheck.exe` from the archive on the PC. It shows the
   graphics card, its driver and OpenGL version and ends with `QuarkTex NG
   support = PASS`, or `FAIL` and the reason. (In a command prompt it prints
   the report and returns 0 or 1; `/gui` opens the window there too.)
2. Copy `quarktexng-windows-x86.dll` and `quarktexng-windows-x86-64.dll`
   into the WinUAE directory or its `plugins` directory.
3. Copy the five libraries (`Warp3D.library`, `agl.library`,
   `minigl.library`, `ogles2.library`, `ogles3.library`) to `LIBS:` in
   AmigaOS. Keep copies of the ones you replace.
4. Set up WinUAE as below.

The libraries and the DLLs belong together: always install both from the
same release.

## WinUAE settings

Two settings are **required**; the others are what QuarkTex NG was tested
and measured with. Each is given as it appears in WinUAE's settings window
and as the line in a `.uae` configuration file.

### 1. Allow native code (required)

**Settings → Host → Miscellaneous → Allow native code**
(`native_code=true`). The Amiga libraries reach the host DLL through
WinUAE's native code interface; without it Warp3D, StormMESA and MiniGL
programs find no driver.

![WinUAE Miscellaneous page with "Allow native code" ticked](docs/images/winuae-allow-native-code.png)

### 2. CPU, FPU and JIT (Settings → Hardware → CPU and FPU)

| Setting | Value | Configuration file | |
| --- | --- | --- | --- |
| CPU | 68040 or 68060 | `cpu_type=68060`, `cpu_model=68060` | recommended |
| CPU speed | **Fastest possible** | `cpu_speed=max` | recommended |
| FPU | **CPU internal** (the 68040's or 68060's own FPU) | `fpu_model=68060` | required: the libraries are built for a 68020-68060 with FPU |
| FPU precision | **Host (80-bit)** | `fpu_msvc_long_double=true` | **required** |
| JIT | **on** | | strongly recommended |
| JIT cache size | **16 MB** (slider at its maximum) | `cachesize=16384` | strongly recommended |
| JIT FPU support | **on** | `compfpu=true` | strongly recommended |
| More compatible | off | `cpu_compatible=false`, `fpu_strict=false` | |

Why these matter:

- **FPU precision: Host (80-bit).** A real 68881, 68040 or 68060 FPU
  computes with 80-bit extended precision. WinUAE's default, *Host
  (64-bit)*, uses 64-bit doubles, and the games then compute values a real
  Amiga does not: in Jedi Knight II the first person weapon never appears,
  in Return to Castle Wolfenstein it disappears during play (their matrices
  become NaN). With *Host (80-bit)* both show. QuarkTex NG checks the
  precision when a library opens and writes a warning into
  `QuarkTexNGLog.txt`. *Softfloat
  (80-bit)* is precise too, but WinUAE cannot combine it with the JIT's FPU
  support, so it is much slower.
- **JIT and JIT FPU support.** The 3D work runs on the PC, but the game
  itself still runs on the emulated 68k; that is where the frame time goes
  (RTCW: about 4.8 ms of a 5.9 ms frame). With the JIT's FPU support turned
  off, Jedi Knight II fell from its 90 fps cap to about 15 fps. *Host
  (80-bit)* keeps working with the JIT FPU on.
- **JIT cache size.** Large games such as RTCW and Jedi Knight II run a lot
  of 68k code; the largest cache (16 MB) keeps it translated.

### 3. RTG board, display and memory

| Setting | Where in WinUAE | Configuration file | |
| --- | --- | --- | --- |
| RTG board | Hardware → RTG board: UAE Zorro III, 64 MB or more | `gfxcard_type=ZorroIII`, `gfxcard_size=64` | required for fullscreen |
| Display | Host → Display: window, full window or fullscreen | `gfx_fullscreen_picasso=true` or `fullwindow` | all three work |
| Z3 Fast RAM | Hardware → RAM: 256 MB or more for large games | `z3mem_size=512` | recommended |
| Sound | Host → Sound enabled; AHI with WinUAE's `uae.audio` driver | `sound_output=exact` | for the games' sound and lip sync |

QuarkTex NG writes each frame into the Amiga's RTG display memory, in the
screen's own format (15-, 16-, 24- and 32-bit modes), so WinUAE shows it like
any other Amiga graphics, scaled and filtered with the rest of the display.
Fullscreen screens get the display mode of their size from Picasso96, so a
game's 1024 × 768 screen opens in a 1024 × 768 mode. On planar or 8-bit
(CLUT) screens QuarkTex NG falls back to drawing in a host window, which
shows only while WinUAE runs in a window.

## Tested games and demos

| Program | API |
| --- | --- |
| Return to Castle Wolfenstein, Star Wars Jedi Knight II | MiniGL |
| OpenLara (Tomb Raider), Hurrican, Open Golf, GLQuake | MiniGL |
| Descent: FreeSpace, BlitzQuake | Warp3D |
| Quake III Arena, Doom 3, OpenMoHAA, GZDoom | ogles2 |
| Wipeout XL | ogles3 |
| ogles2 SDK examples | ogles2 |
| ogles3 1.1 demos (Boing 2026, Boing Ocean, Boing Swarm, Juggler RT, Boing Fluid Storm) | ogles3 |

## Performance

At 640 × 480; the emulated 68k, not the graphics card, sets the limit in
these games, so a faster PC processor goes higher.

| Game | PC | fps |
| --- | --- | --- |
| Return to Castle Wolfenstein, frame cap off (`com_maxfps 0`) | Intel Iris Xe | about 170 |
| Quake III Arena, `timedemo four`, window | Intel Iris Xe | 79.0 (1.0 beta 3) |
| Quake III Arena, `timedemo four`, fullscreen | Intel Iris Xe | 83.6 (1.0 beta 3) |

For comparison, the Quake III port's own figure for an A1200 with PiStorm
and a Raspberry Pi 4 is 80.4 fps. ogles2.library has become faster since:
98 fps against 83 with 1.0 beta 3, on the same PC.
`quake3-gl2 +set sys_nostdout 0 +set nextdemo quit +timedemo 1 +demo four`
prints the result in the Shell.

## Known issues

- MiniGL Classic (the Warp3D-based minigl.library) crashes in fullscreen on
  QuarkTex NG's Warp3D. QuarkTex NG's own minigl.library runs the same games.
- The rotating passport in OpenLara's menu draws dark.
- ogles2/ogles3: shader and program binaries are not offered,
  `glClipControlEXT` needs a host driver with OpenGL 4.5, and
  `OGLES2_CCT_VSYNC` is ignored.
- The hidden parts of a smart refresh window are not updated while another
  window covers them.
- On planar and 8-bit (CLUT) screens the picture is drawn in a host window,
  which shows only while WinUAE runs in a window.
- Descent: FreeSpace crashes WinUAE 6.1 beta 22 and 23 at its start when
  WinUAE's bsdsocket emulation is on (`bsdsocket_emu=true`; reported to
  WinUAE's author). Switch it off for the game, or use Roadshow.
- Quake III (ogles2) can reset the Amiga some seconds after it was ended
  with Ctrl-C while its sound was on. A normal quit does not.

## What's new in 1.2

Everything since 1.1. Many of the fixes come from the reports of Lukasz
Paczko ("Ponki"), who tested on two PCs: thanks!

**New**

- **ogles3.library 1.3**, the interface of the PiStorm ogles3 1.1: OpenGL ES
  3.2's features as extensions of an OpenGL ES 3.1 context. Geometry shaders
  and layered framebuffers, buffer textures, cube map arrays, border
  colours, blending per draw buffer, `glCopyImageSubData`, sample shading,
  multisample arrays, ASTC textures, robustness; advanced blending,
  framebuffer fetch and stencil textures where the PC's driver has them.
- **ogles2.library 1.4**, the version of the PiStorm ogles2.library 1.4.
  Programs that bring a 1.4 library in their drawer, as Doom 3 does, now use
  the installed one.
- **Anisotropic filtering and S3TC textures** (DXT1, DXT3, DXT5) in ogles2
  and ogles3. Doom 3's timedemo went from 45 to 55 fps with them.
- **Multisampling** in ogles2 and ogles3: the context tag
  `OGLES2_CCT_PISTORM_MSAA`, or `SetEnv OGLES2/MSAA 4` (2 up to the graphics
  card's maximum).
- **Upscaling on the PC's GPU** for MiniGL and StormMESA programs:
  `glHint(GL_QUARKTEX_UPSCALE_HINT, method)` scales a smaller viewport up to
  the whole picture (bilinear, SGSR 1, FSR 1).
- **Fewer host calls in ogles2.library**: calls that only take values wait
  in the command buffer. GZDoom's heaviest frame got about 1 ms faster.

**Programs that run or draw right now**

- **Descent: FreeSpace** (Warp3D, the 68k "1.2 beta2" executable, in
  fullscreen): `W3D_SetTexEnv` with no texture no longer writes to a random
  address, textures start with `W3D_NEAREST`, and what the program draws
  itself at `drawmem` between `W3D_LockHardware` and `W3D_UnLockHardware` is
  shown together with the 3D.
- **BlitzQuake** (Warp3D): `W3D_ClearZBuffer` clears also while
  `W3D_ZBUFFERUPDATE` is off.
- **Wipeout XL** (ogles3): `glGen*` and `glDelete*` take more than 64 names a
  call, so the track has its textures.
- **GLQuake** (minigl.library): `glRotatefEXT`/`glRotatefEXTs` take MiniGL's
  `GLROT_*` axes, MiniGL's own 16-bit texture formats work (the lightmaps), a
  texture with a mipmap filter but no mipmaps is drawn, and
  `glBegin(MGL_FLATFAN)` and `MGL_FLATSTRIP` are there.

**Fixed**

- ogles2/ogles3: buffers written by a shader are read back right in contexts
  that share objects with the writer.
- Warp3D/agl: two programs swapping arrays at the same time cannot spoil
  each other's data; agl.library is 30 KB smaller.
- No false FPU warning for programs that set double precision themselves
  (Doom 3).
- `QuarkTexNGLog.txt` names the constant of a MiniGL call that was skipped.

**Advice**

- Give WinUAE Z3 fast RAM, not "megachip" memory: GZDoom's heaviest frame
  went from 74 to 60 ms.

The notes of the earlier versions are with their
[releases](https://github.com/Sdursun/QuarkTexNG/releases).

## Building

Everything builds in Docker; Docker and a POSIX shell (Git Bash on Windows)
are all that is needed:

```sh
./build.sh            # everything, collected in dist/
./build.sh amiga      # Warp3D.library, agl.library; minigl.library, ogles2.library and ogles3.library with MINIGL_SDK, OGLES2_SDK and OGLES3_SDK
./build.sh host       # quarktexng-windows-x86.dll and -x86-64.dll (MinGW-w64)
./build.sh tests      # test programs, see tests/README.md
./build.sh unittest   # the OpenGL command buffer encoder/decoder on the build host
./build.sh generate   # regenerate gl/*.auto.* after editing gl/glFuncs.txt
```

`minigl.library` needs MiniGL's SDK headers, which are not part of this
repository (they are under the Hyperion MiniGL Open Source License):
`MINIGL_SDK=<sdk>/dev/include ./build.sh amiga`. `ogles2.library` needs the
ogles2 SDK (github.com/ladislawv/ogles2, its headers are MIT):
`OGLES2_SDK=<ogles2-sdk>/ogles2/SDK ./build.sh amiga`, and
`ogles3.library` the ogles3 SDK (github.com/ladislawv/ogles3, release 1.1):
`OGLES3_SDK=<ogles3-sdk-1.1> ./build.sh amiga`.

The host DLLs also build with Visual Studio 2022:
`cmake -S . -B build/host-x64 -A x64` and `cmake --build build/host-x64 --config Release`
(`-A Win32` for the 32-bit DLL).

The product name and version are set in one place, `PRODUCT` in
`amiga/Makefile`.

## Tests

`tests/run.ps1` runs reference programs for Warp3D and StormMESA in a
portable copy of WinUAE and compares their frames pixel by pixel with a
reference. `tests/run-app.ps1` runs any Amiga program in that WinUAE, with
frame capture, profiling (`-Profile`), command tracing (`-TraceFrame`),
fullscreen modes and extra WinUAE options. See
[tests/README.md](tests/README.md).

## Repository layout

| Directory | Contents |
| --- | --- |
| `Warp3D.library/` | Warp3D 4 API on the host renderer (68k) |
| `agl.library/` | StormMESA API on OpenGL (68k) |
| `minigl.library/` | MiniGL's shared library interface on OpenGL (68k) |
| `ogles2.library/` | the ogles2 SDK's OpenGL ES 2.0 interface on the host's OpenGL (68k) |
| `ogles3.library/` | OpenGL ES 3.0/3.1 of the ogles3 SDK, built with ogles2.library's sources (68k) |
| `gl/` | 68k bridge to the host, partly generated from `glFuncs.txt` |
| `amiga/` | library skeleton and build files for the 68k side |
| `host/` | host DLL: OpenGL contexts, Warp3D renderer, presenting into Amiga memory |
| `tests/` | reference tests, self-checking tests, WinUAE scripts |
| `docs/` | design notes for each phase of the work |

## License and credits

- **QuarkTex NG** © Serkan DURSUN, released under the GNU Lesser General
  Public License version 3. It is a modified version of QuarkTex, © 2003–2012
  Robert Konrad, under the same license, and is not made or endorsed by him.
  The changes are recorded in the git history and in `docs/`.
- **ogles2.library** implements the interface of the PiStorm ogles2.library
  and its SDK by **R-Typer and Ladislawv**
  ([github.com/ladislawv/ogles2](https://github.com/ladislawv/ogles2)); it
  is built against their SDK's headers and tested with their examples.
- **ogles3.library** implements the interface of the PiStorm ogles3.library
  (OpenGL ES 3.1) and its SDK, also by **R-Typer and Ladislawv**
  ([github.com/ladislawv/ogles3](https://github.com/ladislawv/ogles3)); it
  is built against that SDK's headers and tested with its demos.

The license texts: [License.txt](License.txt) (GNU LGPL v3) and
[COPYING](COPYING) (GNU GPL v3, on which the LGPL v3 builds).

[ThirdParty.txt](ThirdParty.txt) collects the notices of everything made by
others that is in the release or that it is built with, among them the
mingw-w64 runtime that the host DLLs contain (Zope Public License 2.1).

Third-party files in this repository keep their own terms:

- `Warp3D.library/Warp3D.h`, `Warp3D.library/Warp3D.fd`: Warp3D API
  include files, © 1998 Sam Jordan, Hans-Jörg Frieden, Thomas Frieden,
  used unchanged for compatibility with the Warp3D API. They are not under
  the LGPL and are left out of the source in the Aminet archive.
- `agl.library/Amigamesa.h`: from Mesa 1.2, © 1995 Brian Paul, GNU Library
  General Public License version 2 or later.

MiniGL's SDK is not included; building `minigl.library` reads its headers,
which are © Hyperion under the Hyperion MiniGL Open Source License.
