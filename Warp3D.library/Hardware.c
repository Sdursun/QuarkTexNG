#include "w3d.h"

#include <libraries/asl.h> /* W3D_RequestMode's ASLSM_ tags; asl.library itself is not used */
#include <proto/graphics.h>
#include <proto/picasso96.h>

ULONG W3D_CheckDriver(void) {
	LOG;
	return W3D_DRIVER_3DHW;
}
/* A card's driver locks the draw region and sets drawmem to its memory, and
 * some programs draw there themselves between W3D_LockHardware and
 * W3D_UnLockHardware (FreeSpace: its 2D screens and bitmaps; before 1.2
 * drawmem was a buffer nobody showed). An offscreen context (the host
 * draws) gets drawmem pointing at the locked bitmap the same way. Once a
 * lock had no Warp3D command in it (the program wrote there), every lock
 * puts the frame drawn so far into the bitmap (or, on another bitmap than
 * the last one, takes all of that bitmap into the frame) and every unlock
 * puts what the program changed there over the frame (QT_W3D_SYNC), so its
 * 2D and the host's 3D end up in the order they were made; what it writes
 * before a run of drawing commands goes under that run (w3d.h; FreeSpace's
 * briefing: its 2D, a clear of the map, the map, more 2D, the text).
 * Outside the lock, or with a bitmap that cannot be locked, drawmem is a
 * buffer of the draw region's size that nothing shows: a pointer kept past
 * the unlock wrote into a closed screen's memory (FreeSpace's loading
 * screen; the file system then looped over its broken buffers). */
void w3d_shadow(QtContext *qt) {
	W3D_Context *context = &qt->context;
	ULONG size = (ULONG) (context->bprow > 0 ? context->bprow : 0) * (ULONG) (context->height > 0 ? context->height + context->yoffset : 0);
	if (size < 4 * 800 * 600) size = 4 * 800 * 600;
	if (size > qt->shadowSize) {
		/* The smaller one stays allocated until the context goes: the
		 * program may still hold its address. */
		int i;
		for (i = 0; i < 4 && qt->retired[i]; ++i) ;
		if (i < 4) {
			APTR bigger = malloc(size);
			if (bigger) {
				qt->retired[i] = qt->shadow;
				qt->shadow = bigger;
				qt->shadowSize = size;
			}
		}
	}
	context->drawmem = qt->shadow;
}

ULONG W3D_LockHardware(__REGA0(W3D_Context *context)) {
	QtContext *qt = QT(context);
	struct BitMap *bitmap = context->drawregion;
	LOG;
	if (!qt->hwLock && qt->offscreen && bitmap && presentable(bitmap)) {
		struct RenderInfo info;
		LONG lock = p96LockBitMap(bitmap, (UBYTE *) &info, sizeof(info));
		if (lock) {
			qt->hwLock = lock;
			qt->lockedBitmap = bitmap;
			qt->lockedMemory = (ULONG) info.Memory;
			qt->lockedBytesPerRow = (ULONG) info.BytesPerRow;
			qt->lockedFormat = (ULONG) info.RGBFormat;
			context->drawmem = info.Memory;
			/* Another bitmap than at the last sync (double buffering:
			 * W3D_SetDrawRegion has presented the frame into the other
			 * one): this bitmap holds what a card would have drawn into
			 * it, so the frame starts from all of it. */
			if (qt->cpuDraws) {
				w3d_sync(qt, qt->syncedBitmap == bitmap ? QT_W3D_SYNC_OUT : QT_W3D_SYNC_ALL);
				qt->synced = 1;
				qt->syncedBitmap = bitmap;
			}
		}
	}
	if (!qt->hwLock) w3d_shadow(qt);
	qt->commandsInLock = 0;
	qt->lastDrew = 0;
	context->HWlocked = W3D_TRUE;
	return W3D_SUCCESS;
}
void W3D_UnLockHardware(__REGA0(W3D_Context *context)) {
	QtContext *qt = QT(context);
	LOG;
	if (qt->hwLock) {
		if (!qt->commandsInLock) qt->cpuDraws = 1;
		if (qt->cpuDraws) {
			w3d_sync(qt, qt->synced && qt->syncedBitmap == qt->lockedBitmap ? QT_W3D_SYNC_IN : QT_W3D_SYNC_ALL);
			qt->synced = 1;
			qt->syncedBitmap = qt->lockedBitmap;
			qt->dirty = 1;
		}
		p96UnlockBitMap(qt->lockedBitmap, qt->hwLock);
		qt->hwLock = 0;
		w3d_shadow(qt);
	}
	context->HWlocked = W3D_FALSE;
}
void W3D_WaitIdle(__REGA0(W3D_Context *context)) {
	LOG;
	w3d_select(context);
	_glFinish();
}
ULONG W3D_CheckIdle(__REGA0(W3D_Context *context)) {
	LOG;
	w3d_select(context);
	_glFinish();
	return W3D_SUCCESS;
}
/*
 * What the host's renderer does (host/w3d.cpp, host/ffp.cpp), for any
 * destination format. 0.53 answered W3D_FULLY_SUPPORTED to everything but
 * the maximum texture width and height.
 */
static ULONG support(ULONG query) {
	switch (query) {
	case W3D_Q_MAXTEXWIDTH:
	case W3D_Q_MAXTEXHEIGHT:
	case W3D_Q_MAXTEXWIDTH_P:
	case W3D_Q_MAXTEXHEIGHT_P:
		return 2048;

	case W3D_Q_DRAW_POINT: case W3D_Q_DRAW_LINE: case W3D_Q_DRAW_TRIANGLE:
	case W3D_Q_DRAW_POINT_X: case W3D_Q_DRAW_LINE_X:
	case W3D_Q_DRAW_POINT_FX: case W3D_Q_DRAW_LINE_FX:
	case W3D_Q_DRAW_POINT_TEX: case W3D_Q_DRAW_LINE_TEX:
	case W3D_Q_TEXMAPPING: case W3D_Q_BILINEARFILTER: case W3D_Q_MIPMAPPING: case W3D_Q_MMFILTER:
	case W3D_Q_LINEAR_REPEAT: case W3D_Q_LINEAR_CLAMP:
	case W3D_Q_PERSPECTIVE: case W3D_Q_PERSP_REPEAT: case W3D_Q_PERSP_CLAMP:
	case W3D_Q_ENV_REPLACE: case W3D_Q_ENV_DECAL: case W3D_Q_ENV_MODULATE: case W3D_Q_ENV_BLEND:
	case W3D_Q_WRAP_ASYM: case W3D_Q_BLEND_DECAL_FOG: case W3D_Q_CHROMATEST:
	case W3D_Q_RECTTEXTURES: case W3D_Q_PALETTECONV:
	case W3D_Q_FLATSHADING: case W3D_Q_GOURAUDSHADING:
	case W3D_Q_ZBUFFER: case W3D_Q_ZBUFFERUPDATE: case W3D_Q_ZCOMPAREMODES:
	case W3D_Q_ALPHATEST: case W3D_Q_ALPHATESTMODES:
	case W3D_Q_BLENDING: case W3D_Q_SRCFACTORS: case W3D_Q_DESTFACTORS: case W3D_Q_ONE_ONE:
	case W3D_Q_FOGGING: case W3D_Q_LINEAR: case W3D_Q_EXPONENTIAL: case W3D_Q_S_EXPONENTIAL:
	case W3D_Q_SCISSOR: case W3D_Q_LOGICOP: case W3D_Q_MASKING:
	case W3D_Q_STENCILBUFFER: case W3D_Q_STENCIL_MASK: case W3D_Q_STENCIL_FUNC:
	case W3D_Q_STENCIL_SFAIL: case W3D_Q_STENCIL_DPFAIL: case W3D_Q_STENCIL_DPPASS: case W3D_Q_STENCIL_WRMASK:
		return W3D_FULLY_SUPPORTED;

	case W3D_Q_INTERPOLATED: /* drawn as exp2 fog */
		return W3D_PARTIALLY_SUPPORTED;

	/* No specular colour,
	 * stippling, antialiasing, dithering, volume textures or culling. */
	default:
		return W3D_NOT_SUPPORTED;
	}
}

ULONG W3D_Query(__REGA0(W3D_Context *context), __REGD0(ULONG query), __REGD1(ULONG destfmt)) {
	LOG;
	return support(query);
}
ULONG W3D_GetTexFmtInfo(__REGA0(W3D_Context *context), __REGD0(ULONG texfmt), __REGD1(ULONG destfmt)) {
	LOG;
	return W3D_TEXFMT_FAST | W3D_TEXFMT_SUPPORTED;
}
ULONG W3D_GetDriverState(__REGA0(W3D_Context *context)) {
	LOG;
	return W3D_SUCCESS;
}
ULONG W3D_GetDestFmt(void) {
	LOG;
	return W3D_FMT_CLUT | W3D_FMT_R5G5B5 | W3D_FMT_B5G5R5 | W3D_FMT_R5G5B5PC | W3D_FMT_B5G5R5PC |
		W3D_FMT_R5G6B5 | W3D_FMT_B5G6R5 | W3D_FMT_R5G6B5PC | W3D_FMT_B5G6R5PC | W3D_FMT_R8G8B8 |
		W3D_FMT_B8G8R8 | W3D_FMT_A8R8G8B8 | W3D_FMT_A8B8G8R8 | W3D_FMT_R8G8B8A8 | W3D_FMT_B8G8R8A8;
}
W3D_Driver **W3D_GetDrivers(void) {
	LOG;
	return drivers;
}
ULONG W3D_QueryDriver(__REGA0(W3D_Driver* driver), __REGD0(ULONG query), __REGD1(ULONG destfmt)) {
	LOG;
	return support(query);
}
ULONG W3D_GetDriverTexFmtInfo(__REGA0(W3D_Driver* driver), __REGD0(ULONG query), __REGD1(ULONG destfmt)) {
	LOG;
	return W3D_TEXFMT_FAST | W3D_TEXFMT_SUPPORTED;
}
ULONG W3D_RequestMode(__REGA0(struct TagItem *taglist)) {
	int i;
	//ULONG modeID = 0;
	ULONG fmt = 0;
	//struct ScreenModeRequester *requester = AllocAslRequest(ASL_ScreenModeRequest, NULL);
	LOG;
	for (i = 0; taglist[i].ti_Tag != TAG_DONE; ++i) {
		switch (taglist[i].ti_Tag) {
		case W3D_SMR_SIZEFILTER: taglist[i].ti_Tag = TAG_IGNORE; break;
		case W3D_SMR_DRIVER: taglist[i].ti_Tag = TAG_IGNORE; break;
		//case W3D_SMR_DESTFMT: taglist[i].ti_Tag = TAG_IGNORE; break;
		case W3D_SMR_DESTFMT:
			taglist[i].ti_Tag = P96MA_FormatsAllowed;
			if (taglist[i].ti_Data & W3D_FMT_CLUT) fmt |= RGBFF_CLUT;
			if (taglist[i].ti_Data & W3D_FMT_R5G5B5) fmt |= RGBFF_HICOLOR;
			if (taglist[i].ti_Data & W3D_FMT_B5G5R5) fmt |= RGBFF_HICOLOR;
			if (taglist[i].ti_Data & W3D_FMT_R5G5B5PC) fmt |= RGBFF_HICOLOR;
			if (taglist[i].ti_Data & W3D_FMT_B5G5R5PC) fmt |= RGBFF_HICOLOR;
			if (taglist[i].ti_Data & W3D_FMT_R5G6B5) fmt |= RGBFF_HICOLOR;
			if (taglist[i].ti_Data & W3D_FMT_B5G6R5) fmt |= RGBFF_HICOLOR;
			if (taglist[i].ti_Data & W3D_FMT_R5G6B5PC) fmt |= RGBFF_HICOLOR;
			if (taglist[i].ti_Data & W3D_FMT_B5G6R5PC) fmt |= RGBFF_HICOLOR;
			/* 24-bit as well as 32-bit: the host writes frames into either,
			 * and uaegfx's true colour modes are all 32-bit. */
			if (taglist[i].ti_Data & W3D_FMT_R8G8B8) fmt |= RGBFF_TRUECOLOR | RGBFF_TRUEALPHA;
			if (taglist[i].ti_Data & W3D_FMT_B8G8R8) fmt |= RGBFF_TRUECOLOR | RGBFF_TRUEALPHA;
			if (taglist[i].ti_Data & W3D_FMT_A8R8G8B8) fmt |= RGBFF_TRUEALPHA;
			if (taglist[i].ti_Data & W3D_FMT_A8B8G8R8) fmt |= RGBFF_TRUEALPHA;
			if (taglist[i].ti_Data & W3D_FMT_R8G8B8A8) fmt |= RGBFF_TRUEALPHA;
			if (taglist[i].ti_Data & W3D_FMT_B8G8R8A8) fmt |= RGBFF_TRUEALPHA;
			taglist[i].ti_Data = fmt;
			break;
		case W3D_SMR_TYPE: taglist[i].ti_Tag = TAG_IGNORE; break;
		
		case ASLSM_MinWidth: taglist[i].ti_Tag = P96MA_MinWidth; break;
		case ASLSM_MinHeight: taglist[i].ti_Tag = P96MA_MinHeight; break;
		case ASLSM_MaxWidth: taglist[i].ti_Tag = P96MA_MaxWidth; break;
		case ASLSM_MaxHeight: taglist[i].ti_Tag = P96MA_MaxHeight; break;
		case ASLSM_MinDepth: taglist[i].ti_Tag = P96MA_MinDepth; break;
		case ASLSM_MaxDepth: taglist[i].ti_Tag = P96MA_MaxDepth; break;
		}
	}
	//AslRequest(requester, taglist);
	//modeID = requester->sm_DisplayID;
	//FreeAslRequest(requester);
	return p96RequestModeIDTagList(taglist);
	//return modeID;
}
W3D_Driver *W3D_TestMode(__REGD0(ULONG ModeID)) {
	LOG;
	return &driver;
}