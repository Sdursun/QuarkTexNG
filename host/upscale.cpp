// Upscaling a viewport's rectangle to the whole picture (upscale.h).
//
// The rectangle is copied (glBlitFramebuffer) into a texture of its size;
// one pass draws the scaled picture over the whole framebuffer object of the
// context, or two for FSR 1 (EASU into a texture of the full size, RCAS from
// it). The passes are a triangle over the target drawn with a vertex array
// object of our own and no attributes. The application's state is saved
// with glPushAttrib and, for what that leaves out (program, vertex array
// object, framebuffer bindings, unpack buffer), by hand.
//
// The shaders are written for OpenGL's bottom-up pictures: SGSR 1 comes from
// its GLSL (OpenGL ES) version as it is; EASU and RCAS work in texel
// coordinates and are the same either way up.
#include "gl3.h"
#include <cmath>
#include <cstdio>
#include <string>
#include "present.h"
#include "upscale.h"

void qt_report(const char* message);

#ifndef GL_FRAMEBUFFER
#define GL_FRAMEBUFFER 0x8D40
#define GL_COLOR_ATTACHMENT0 0x8CE0
#define GL_FRAMEBUFFER_COMPLETE 0x8CD5
#endif
#ifndef GL_READ_FRAMEBUFFER
#define GL_READ_FRAMEBUFFER 0x8CA8
#define GL_DRAW_FRAMEBUFFER 0x8CA9
#define GL_READ_FRAMEBUFFER_BINDING 0x8CAA
#define GL_DRAW_FRAMEBUFFER_BINDING 0x8CA6
#endif
#define QT_GL_CURRENT_PROGRAM 0x8B8D
#define QT_GL_VERTEX_ARRAY_BINDING 0x85B5
#define QT_GL_ACTIVE_TEXTURE 0x84E0
#define QT_GL_TEXTURE0 0x84C0
#define QT_GL_SAMPLER_BINDING 0x8919
#define QT_GL_PIXEL_UNPACK_BUFFER 0x88EC
#define QT_GL_PIXEL_UNPACK_BUFFER_BINDING 0x88EF
#define QT_GL_FRAMEBUFFER_SRGB 0x8DB9
#define QT_GL_RASTERIZER_DISCARD 0x8C89
#define QT_GL_MULTISAMPLE 0x809D

namespace upscale {
	namespace {
		const char* vertexSource =
			"#version 400\n"
			"out vec2 uv;\n"
			"void main() {\n"
			"	vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);\n"
			"	uv = p;\n"
			"	gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);\n"
			"}\n";

		// con0-con3: EASU's constants (FsrEasuCon); con0.x RCAS's sharpness
		// (exp2(-stops)); viewport: SGSR's 1/width, 1/height, width, height
		// of the source.
		const char* fragmentHead =
			"#version 400\n"
			"uniform sampler2D src;\n"
			"uniform vec4 con0, con1, con2, con3, viewport;\n"
			"in vec2 uv;\n"
			"out vec4 color;\n";

		const char* bilinearSource =
			"void main() { color = vec4(textureLod(src, uv, 0.0).rgb, 1.0); }\n";

		// Snapdragon Game Super Resolution 1 (github.com/SnapdragonStudios/
		// snapdragon-gsr, sgsr/v1/include/glsl/sgsr1_shader_mobile.frag),
		// operation mode 1 (RGBA, green as luma).
		// Copyright (c) 2025, Qualcomm Innovation Center, Inc. All rights
		// reserved. SPDX-License-Identifier: BSD-3-Clause
		const char* sgsrSource =
			"#define EdgeThreshold 8.0/255.0\n"
			"#define EdgeSharpness 2.0\n"
			"float fastLanczos2(float x) {\n"
			"	float wA = x - 4.0;\n"
			"	float wB = x * wA - wA;\n"
			"	wA *= wA;\n"
			"	return wB * wA;\n"
			"}\n"
			"vec2 weightY(float dx, float dy, float c, float std) {\n"
			"	float x = ((dx * dx) + (dy * dy)) * 0.55 + clamp(abs(c) * std, 0.0, 1.0);\n"
			"	float w = fastLanczos2(x);\n"
			"	return vec2(w, w * c);\n"
			"}\n"
			"void main() {\n"
			"	const int mode = 1;\n"
			"	vec4 ViewportInfo = viewport;\n"
			"	vec4 c;\n"
			"	c.xyz = textureLod(src, uv, 0.0).xyz;\n"
			"	c.w = 0.0;\n"
			"	vec2 imgCoord = ((uv * ViewportInfo.zw) + vec2(-0.5, 0.5));\n"
			"	vec2 imgCoordPixel = floor(imgCoord);\n"
			"	vec2 coord = (imgCoordPixel * ViewportInfo.xy);\n"
			"	vec2 pl = (imgCoord + (-imgCoordPixel));\n"
			"	vec4 left = textureGather(src, coord, mode);\n"
			"	float edgeVote = abs(left.z - left.y) + abs(c[mode] - left.y) + abs(c[mode] - left.z);\n"
			"	if (edgeVote > EdgeThreshold) {\n"
			"		coord.x += ViewportInfo.x;\n"
			"		vec4 right = textureGather(src, coord + vec2(ViewportInfo.x, 0.0), mode);\n"
			"		vec4 upDown;\n"
			"		upDown.xy = textureGather(src, coord + vec2(0.0, -ViewportInfo.y), mode).wz;\n"
			"		upDown.zw = textureGather(src, coord + vec2(0.0, ViewportInfo.y), mode).yx;\n"
			"		float mean = (left.y + left.z + right.x + right.w) * 0.25;\n"
			"		left = left - vec4(mean);\n"
			"		right = right - vec4(mean);\n"
			"		upDown = upDown - vec4(mean);\n"
			"		c.w = c[mode] - mean;\n"
			"		float sum = (((((abs(left.x) + abs(left.y)) + abs(left.z)) + abs(left.w)) + (((abs(right.x) + abs(right.y)) + abs(right.z)) + abs(right.w))) + (((abs(upDown.x) + abs(upDown.y)) + abs(upDown.z)) + abs(upDown.w)));\n"
			"		float std = 2.181818 / sum;\n"
			"		vec2 aWY = weightY(pl.x, pl.y + 1.0, upDown.x, std);\n"
			"		aWY += weightY(pl.x - 1.0, pl.y + 1.0, upDown.y, std);\n"
			"		aWY += weightY(pl.x - 1.0, pl.y - 2.0, upDown.z, std);\n"
			"		aWY += weightY(pl.x, pl.y - 2.0, upDown.w, std);\n"
			"		aWY += weightY(pl.x + 1.0, pl.y - 1.0, left.x, std);\n"
			"		aWY += weightY(pl.x, pl.y - 1.0, left.y, std);\n"
			"		aWY += weightY(pl.x, pl.y, left.z, std);\n"
			"		aWY += weightY(pl.x + 1.0, pl.y, left.w, std);\n"
			"		aWY += weightY(pl.x - 1.0, pl.y - 1.0, right.x, std);\n"
			"		aWY += weightY(pl.x - 2.0, pl.y - 1.0, right.y, std);\n"
			"		aWY += weightY(pl.x - 2.0, pl.y, right.z, std);\n"
			"		aWY += weightY(pl.x - 1.0, pl.y, right.w, std);\n"
			"		float finalY = aWY.y / aWY.x;\n"
			"		float maxY = max(max(left.y, left.z), max(right.x, right.w));\n"
			"		float minY = min(min(left.y, left.z), min(right.x, right.w));\n"
			"		finalY = clamp(EdgeSharpness * finalY, minY, maxY);\n"
			"		float deltaY = finalY - c.w;\n"
			"		deltaY = clamp(deltaY, -23.0 / 255.0, 23.0 / 255.0);\n"
			"		c.x = clamp((c.x + deltaY), 0.0, 1.0);\n"
			"		c.y = clamp((c.y + deltaY), 0.0, 1.0);\n"
			"		c.z = clamp((c.z + deltaY), 0.0, 1.0);\n"
			"	}\n"
			"	color = vec4(c.xyz, 1.0);\n"
			"}\n";

		// FSR 1's EASU in atyuwen's mobile form, 32-bit, with AMD's deringing
		// (VulkanV3D server/scale/fsr_mobile.glsl).
		// Copyright (c) 2021 atyuwen (gist.github.com/atyuwen/
		// 78d6e810e6d0f7fd4aa6207d416f2eeb), MIT License; based on AMD's
		// ffx_fsr1.h, Copyright (c) 2021 Advanced Micro Devices, Inc., MIT
		// License.
		const char* easuSource =
			"void tap2(inout vec2 aCR, inout vec2 aCG, inout vec2 aCB, inout vec2 aW, vec2 offX, vec2 offY, vec2 dir, vec2 len,\n"
			"		float lob, float clp, vec2 cR, vec2 cG, vec2 cB) {\n"
			"	vec2 vX = offX * dir.xx + offY * dir.yy;\n"
			"	vec2 vY = offX * (-dir.yy) + offY * dir.xx;\n"
			"	vX *= len.x;\n"
			"	vY *= len.y;\n"
			"	vec2 d2 = min(vX * vX + vY * vY, vec2(clp));\n"
			"	vec2 wB = vec2(2.0 / 5.0) * d2 - 1.0;\n"
			"	vec2 wA = vec2(lob) * d2 - 1.0;\n"
			"	wB *= wB;\n"
			"	wA *= wA;\n"
			"	wB = vec2(25.0 / 16.0) * wB - (25.0 / 16.0 - 1.0);\n"
			"	vec2 w = wB * wA;\n"
			"	aCR += cR * w;\n"
			"	aCG += cG * w;\n"
			"	aCB += cB * w;\n"
			"	aW += w;\n"
			"}\n"
			"vec3 easu(vec2 ip) {\n"
			"	vec2 pp = ip * con0.xy + con0.zw;\n"
			"	vec2 tc = (pp + 0.5) * con1.xy;\n"
			"	vec3 sA = textureLod(src, tc - vec2(0.0, con1.y), 0.0).rgb;\n"
			"	vec3 sB = textureLod(src, tc - vec2(con1.x, 0.0), 0.0).rgb;\n"
			"	vec3 sC = textureLod(src, tc, 0.0).rgb;\n"
			"	vec3 sD = textureLod(src, tc + vec2(con1.x, 0.0), 0.0).rgb;\n"
			"	vec3 sE = textureLod(src, tc + vec2(0.0, con1.y), 0.0).rgb;\n"
			"	float lA = sA.r * 0.5 + sA.g, lB = sB.r * 0.5 + sB.g, lC = sC.r * 0.5 + sC.g;\n"
			"	float lD = sD.r * 0.5 + sD.g, lE = sE.r * 0.5 + sE.g;\n"
			"	float dc = lD - lC, cb = lC - lB;\n"
			"	float lenX = 1.0 / max(max(abs(dc), abs(cb)), 1e-8);\n"
			"	float dirX = lD - lB;\n"
			"	lenX = clamp(abs(dirX) * lenX, 0.0, 1.0);\n"
			"	lenX *= lenX;\n"
			"	float ec = lE - lC, ca = lC - lA;\n"
			"	float lenY = 1.0 / max(max(abs(ec), abs(ca)), 1e-8);\n"
			"	float dirY = lE - lA;\n"
			"	lenY = clamp(abs(dirY) * lenY, 0.0, 1.0);\n"
			"	float len = lenY * lenY + lenX;\n"
			"	vec2 dir = vec2(dirX, dirY);\n"
			"	float dirR = dot(dir, dir);\n"
			"	if (dirR < 1.0 / 64.0) return sC;\n"
			"	dir *= inversesqrt(dirR);\n"
			"	len = len * 0.5;\n"
			"	len *= len;\n"
			"	float stretch = dot(dir, dir) / max(abs(dir.x), abs(dir.y));\n"
			"	vec2 len2 = vec2(1.0 + (stretch - 1.0) * len, 1.0 - 0.5 * len);\n"
			"	float lob = 0.5 + ((1.0 / 4.0 - 0.04) - 0.5) * len;\n"
			"	float clp = 1.0 / lob;\n"
			"	vec2 fp = floor(pp);\n"
			"	pp -= fp;\n"
			"	vec2 p0 = fp * con1.xy + con1.zw;\n"
			"	vec2 p1 = p0 + con2.xy;\n"
			"	vec2 p2 = p0 + con2.zw;\n"
			"	vec2 p3 = p0 + con3.xy;\n"
			"	p0.y -= con1.w;\n"
			"	p3.y += con1.w;\n"
			"	vec4 fgcbR = textureGather(src, p0, 0), fgcbG = textureGather(src, p0, 1), fgcbB = textureGather(src, p0, 2);\n"
			"	vec4 ijfeR = textureGather(src, p1, 0), ijfeG = textureGather(src, p1, 1), ijfeB = textureGather(src, p1, 2);\n"
			"	vec4 klhgR = textureGather(src, p2, 0), klhgG = textureGather(src, p2, 1), klhgB = textureGather(src, p2, 2);\n"
			"	vec4 nokjR = textureGather(src, p3, 0), nokjG = textureGather(src, p3, 1), nokjB = textureGather(src, p3, 2);\n"
			"	vec2 pR = vec2(0.0), pG = vec2(0.0), pB = vec2(0.0), pW = vec2(0.0);\n"
			"	tap2(pR, pG, pB, pW, vec2(1.0, 0.0) - pp.xx, vec2(-1.0, -1.0) - pp.yy, dir, len2, lob, clp, fgcbR.zw, fgcbG.zw, fgcbB.zw);\n"
			"	tap2(pR, pG, pB, pW, vec2(-1.0, 0.0) - pp.xx, vec2(1.0, 1.0) - pp.yy, dir, len2, lob, clp, ijfeR.xy, ijfeG.xy, ijfeB.xy);\n"
			"	tap2(pR, pG, pB, pW, vec2(0.0, -1.0) - pp.xx, vec2(0.0, 0.0) - pp.yy, dir, len2, lob, clp, ijfeR.zw, ijfeG.zw, ijfeB.zw);\n"
			"	tap2(pR, pG, pB, pW, vec2(1.0, 2.0) - pp.xx, vec2(1.0, 1.0) - pp.yy, dir, len2, lob, clp, klhgR.xy, klhgG.xy, klhgB.xy);\n"
			"	tap2(pR, pG, pB, pW, vec2(2.0, 1.0) - pp.xx, vec2(0.0, 0.0) - pp.yy, dir, len2, lob, clp, klhgR.zw, klhgG.zw, klhgB.zw);\n"
			"	tap2(pR, pG, pB, pW, vec2(0.0, 1.0) - pp.xx, vec2(2.0, 2.0) - pp.yy, dir, len2, lob, clp, nokjR.xy, nokjG.xy, nokjB.xy);\n"
			"	vec3 f = vec3(ijfeR.z, ijfeG.z, ijfeB.z), g = vec3(klhgR.w, klhgG.w, klhgB.w);\n"
			"	vec3 j = vec3(ijfeR.y, ijfeG.y, ijfeB.y), k = vec3(klhgR.x, klhgG.x, klhgB.x);\n"
			"	vec3 min4 = min(min(min(f, g), j), k);\n"
			"	vec3 max4 = max(max(max(f, g), j), k);\n"
			"	vec3 c = vec3(pR.x + pR.y, pG.x + pG.y, pB.x + pB.y) / (pW.x + pW.y);\n"
			"	return min(max4, max(min4, c));\n"
			"}\n"
			"void main() { color = vec4(easu(floor(gl_FragCoord.xy)), 1.0); }\n";

		// FSR 1's RCAS (AMD ffx_fsr1.h FsrRcasF, MIT License, Copyright (c)
		// 2021 Advanced Micro Devices, Inc.), 32-bit, without the noise
		// removal; the source has the target's size.
		const char* rcasSource =
			"#define FSR_RCAS_LIMIT (0.25 - (1.0 / 16.0))\n"
			"vec3 at(ivec2 p) { return texelFetch(src, clamp(p, ivec2(0), textureSize(src, 0) - 1), 0).rgb; }\n"
			"void main() {\n"
			"	ivec2 sp = ivec2(gl_FragCoord.xy);\n"
			"	vec3 b = at(sp + ivec2(0, -1)), d = at(sp + ivec2(-1, 0)), e = at(sp);\n"
			"	vec3 f = at(sp + ivec2(1, 0)), h = at(sp + ivec2(0, 1));\n"
			"	vec3 mn4 = min(min(b, d), min(f, h));\n"
			"	vec3 mx4 = max(max(b, d), max(f, h));\n"
			"	vec3 hitMin = min(mn4, e) / max(4.0 * mx4, vec3(1e-5));\n"
			"	vec3 hitMax = (1.0 - max(mx4, e)) / min(4.0 * mn4 - 4.0, vec3(-1e-5));\n"
			"	vec3 lobeRGB = max(-hitMin, hitMax);\n"
			"	float lobe = max(-FSR_RCAS_LIMIT, min(max(lobeRGB.r, max(lobeRGB.g, lobeRGB.b)), 0.0)) * con0.x;\n"
			"	float rcpL = 1.0 / (4.0 * lobe + 1.0);\n"
			"	color = vec4(clamp((lobe * (b + d + h + f) + e) * rcpL, 0.0, 1.0), 1.0);\n"
			"}\n";

		const char* const names[Methods] = {"off", "bilinear", "SGSR 1", "FSR 1 (EASU + RCAS)", "EASU", "RCAS"};

		GLuint compile(GLenum type, const char* head, const char* body) {
			GLuint shader = gl3::CreateShader(type);
			const GLchar* sources[2] = {head, body};
			gl3::ShaderSource(shader, body ? 2 : 1, sources, 0);
			gl3::CompileShader(shader);
			GLint ok = 0;
			gl3::GetShaderiv(shader, GL_COMPILE_STATUS, &ok);
			if (!ok) {
				char log[1024] = "";
				gl3::GetShaderInfoLog(shader, sizeof(log), 0, log);
				qt_report((std::string("Upscale: a shader did not compile: ") + log).c_str());
				gl3::DeleteShader(shader);
				return 0;
			}
			return shader;
		}

		GLuint link(GLuint vertex, const char* fragmentBody) {
			GLuint fragment = compile(GL_FRAGMENT_SHADER, fragmentHead, fragmentBody);
			if (!fragment) return 0;
			GLuint program = gl3::CreateProgram();
			gl3::AttachShader(program, vertex);
			gl3::AttachShader(program, fragment);
			gl3::LinkProgram(program);
			gl3::DeleteShader(fragment);
			GLint ok = 0;
			gl3::GetProgramiv(program, GL_LINK_STATUS, &ok);
			if (!ok) {
				qt_report("Upscale: a program did not link");
				gl3::DeleteProgram(program);
				return 0;
			}
			gl3::UseProgram(program);
			gl3::Uniform1i(gl3::GetUniformLocation(program, "src"), 0);
			return program;
		}

		bool build(State& s) {
			if (s.failed) return false;
			if (s.vao) return true;
			if (!gl3::load()) {
				s.failed = true;
				return false;
			}
			// link() makes each program current to set its sampler: the
			// application's goes back afterwards.
			GLint current = 0;
			glGetIntegerv(QT_GL_CURRENT_PROGRAM, &current);
			GLuint vertex = compile(GL_VERTEX_SHADER, vertexSource, 0);
			const char* bodies[Methods] = {0, bilinearSource, sgsrSource, easuSource, easuSource, rcasSource};
			bool all = vertex != 0;
			for (int m = 1; all && m < Methods; ++m) {
				if (m == Fsr) s.programs[m] = s.programs[Easu] ? s.programs[Easu] : 0;
				if (!s.programs[m] && !(s.programs[m] = link(vertex, bodies[m]))) all = false;
				if (m == Easu && s.programs[Fsr]) s.programs[m] = s.programs[Fsr];
			}
			if (vertex) gl3::DeleteShader(vertex);
			gl3::UseProgram(static_cast<GLuint>(current));
			if (!all) {
				destroy(s);
				s.failed = true;
				return false;
			}
			gl3::GenVertexArrays(1, &s.vao);
			gl3::GenFramebuffers(1, &s.fbo);
			return true;
		}

		// A texture of width x height (RGBA8, linear, clamped), kept while
		// its size is the same.
		void texture(GLuint& name, int& w, int& h, int width, int height) {
			if (name && w == width && h == height) return;
			if (!name) glGenTextures(1, &name);
			glBindTexture(GL_TEXTURE_2D, name);
			glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, 0);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
			w = width;
			h = height;
		}

		// The first OpenGL errors of the steps, logged (a few at most).
		int errorsLogged;
		void check(const char* where) {
			GLenum error = glGetError();
			if (!error || errorsLogged >= 8) return;
			++errorsLogged;
			char line[96];
			snprintf(line, sizeof(line), "Upscale: OpenGL error 0x%X at %s", error, where);
			qt_report(line);
		}

		// One pass from the texture into the bound draw framebuffer.
		void pass(const State& s, int method, GLuint from, int width, int height, const float con[4][4], const float view[4]) {
			GLuint program = s.programs[method];
			gl3::UseProgram(program);
			const char* const conNames[4] = {"con0", "con1", "con2", "con3"};
			for (int i = 0; i < 4; ++i) {
				GLint at = gl3::GetUniformLocation(program, conNames[i]);
				if (at >= 0) gl3::Uniform4f(at, con[i][0], con[i][1], con[i][2], con[i][3]);
			}
			GLint at = gl3::GetUniformLocation(program, "viewport");
			if (at >= 0) gl3::Uniform4f(at, view[0], view[1], view[2], view[3]);
			glBindTexture(GL_TEXTURE_2D, from);
			glViewport(0, 0, width, height);
			glDrawArrays(GL_TRIANGLES, 0, 3);
			check("a pass");
		}
	}

	bool run(State& s, const present::Framebuffer& f, int method, int sharpness) {
		if (method <= Off || method >= Methods || !f.fbo || f.core || !build(s)) return false;
		GLint view[4] = {0, 0, 0, 0};
		glGetIntegerv(GL_VIEWPORT, view);
		int x = view[0] < 0 ? 0 : view[0], y = view[1] < 0 ? 0 : view[1];
		int w = view[0] + view[2] > f.width ? f.width - x : view[0] + view[2] - x;
		int h = view[1] + view[3] > f.height ? f.height - y : view[1] + view[3] - y;
		if (w <= 0 || h <= 0) return false;
		const int W = f.width, H = f.height;
		if (s.loggedMethod != method || s.loggedWidth != w || s.loggedHeight != h) {
			s.loggedMethod = method;
			s.loggedWidth = w;
			s.loggedHeight = h;
			char line[128];
			snprintf(line, sizeof(line), "Upscale: %s, %dx%d -> %dx%d", names[method], w, h, W, H);
			qt_report(line);
		}

		// What glPushAttrib leaves out.
		GLint program = 0, vao = 0, active = QT_GL_TEXTURE0, draw = 0, read = 0, unpack = 0, sampler = 0;
		glGetIntegerv(QT_GL_CURRENT_PROGRAM, &program);
		glGetIntegerv(QT_GL_VERTEX_ARRAY_BINDING, &vao);
		glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &draw);
		glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &read);
		glGetIntegerv(QT_GL_PIXEL_UNPACK_BUFFER_BINDING, &unpack);
		glGetIntegerv(QT_GL_ACTIVE_TEXTURE, &active);
		check("the start");
		glPushAttrib(GL_ALL_ATTRIB_BITS);
		gl3::ActiveTexture(QT_GL_TEXTURE0);
		GLint texture0 = 0;
		glGetIntegerv(GL_TEXTURE_BINDING_2D, &texture0);
		glGetIntegerv(QT_GL_SAMPLER_BINDING, &sampler);
		if (sampler) gl3::BindSampler(0, 0);
		if (unpack) gl3::BindBuffer(QT_GL_PIXEL_UNPACK_BUFFER, 0);

		glDisable(GL_DEPTH_TEST);
		glDisable(GL_STENCIL_TEST);
		glDisable(GL_BLEND);
		glDisable(GL_SCISSOR_TEST);
		glDisable(GL_CULL_FACE);
		glDisable(GL_ALPHA_TEST);
		glDisable(GL_COLOR_LOGIC_OP);
		glDisable(GL_DITHER);
		glDisable(QT_GL_FRAMEBUFFER_SRGB);
		glDisable(QT_GL_RASTERIZER_DISCARD);
		glDisable(QT_GL_MULTISAMPLE);
		for (int i = 0; i < 6; ++i) glDisable(GL_CLIP_PLANE0 + i);
		glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
		glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
		gl3::BindVertexArray(s.vao);

		// The rectangle into a texture of its size.
		texture(s.source, s.sourceWidth, s.sourceHeight, w, h);
		gl3::BindFramebuffer(GL_DRAW_FRAMEBUFFER, s.fbo);
		gl3::FramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, s.source, 0);
		gl3::BindFramebuffer(GL_READ_FRAMEBUFFER, f.fbo);
		glReadBuffer(GL_COLOR_ATTACHMENT0);
		gl3::BlitFramebuffer(x, y, x + w, y + h, 0, 0, w, h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
		check("the copy of the rectangle");

		float con[4][4] = {{0}};
		float sourceView[4] = {1.0f / w, 1.0f / h, static_cast<float>(w), static_cast<float>(h)};
		// FsrEasuCon: input viewport and size w x h, output W x H.
		float easuCon[4][4] = {
			{static_cast<float>(w) / W, static_cast<float>(h) / H, 0.5f * w / W - 0.5f, 0.5f * h / H - 0.5f},
			{1.0f / w, 1.0f / h, 1.0f / w, -1.0f / h},
			{-1.0f / w, 2.0f / h, 1.0f / w, 2.0f / h},
			{0.0f, 4.0f / h, 0.0f, 0.0f}};
		float rcasCon[4][4] = {{static_cast<float>(pow(2.0, -(sharpness < 0 ? 0 : sharpness) / 100.0)), 0, 0, 0}};

		bool twoPasses = method == Fsr || (method == Rcas && (w != W || h != H));
		GLuint into = s.source;
		if (twoPasses) {
			// EASU (FSR) or bilinear (RCAS) into a texture of the full size.
			texture(s.middle, s.middleWidth, s.middleHeight, W, H);
			gl3::FramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, s.middle, 0);
			pass(s, method == Fsr ? Easu : Bilinear, s.source, W, H, method == Fsr ? easuCon : con, sourceView);
			into = s.middle;
		}
		gl3::BindFramebuffer(GL_DRAW_FRAMEBUFFER, f.fbo);
		glDrawBuffer(GL_COLOR_ATTACHMENT0);
		int last = twoPasses ? Rcas : method;
		pass(s, last, into, W, H, last == Rcas ? rcasCon : last == Easu ? easuCon : con, sourceView);

		gl3::BindFramebuffer(GL_DRAW_FRAMEBUFFER, s.fbo);
		gl3::FramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, 0, 0);
		gl3::BindFramebuffer(GL_DRAW_FRAMEBUFFER, static_cast<GLuint>(draw));
		gl3::BindFramebuffer(GL_READ_FRAMEBUFFER, static_cast<GLuint>(read));
		glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(texture0));
		if (sampler) gl3::BindSampler(0, static_cast<GLuint>(sampler));
		if (unpack) gl3::BindBuffer(QT_GL_PIXEL_UNPACK_BUFFER, static_cast<GLuint>(unpack));
		gl3::BindVertexArray(static_cast<GLuint>(vao));
		gl3::UseProgram(static_cast<GLuint>(program));
		glPopAttrib();
		gl3::ActiveTexture(static_cast<GLenum>(active));
		check("the end");
		return true;
	}

	void destroy(State& s) {
		if (!gl3::DeleteProgram) return;
		for (int m = 1; m < Methods; ++m) {
			if (!s.programs[m]) continue;
			GLuint p = s.programs[m];
			for (int n = m; n < Methods; ++n)
				if (s.programs[n] == p) s.programs[n] = 0;
			gl3::DeleteProgram(p);
		}
		if (s.vao) gl3::DeleteVertexArrays(1, &s.vao);
		if (s.fbo) gl3::DeleteFramebuffers(1, &s.fbo);
		if (s.source) glDeleteTextures(1, &s.source);
		if (s.middle) glDeleteTextures(1, &s.middle);
		s.vao = s.fbo = s.source = s.middle = 0;
		s.sourceWidth = s.sourceHeight = s.middleWidth = s.middleHeight = 0;
	}
}
