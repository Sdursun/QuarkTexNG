#ifndef QUARKTEX_ASTC_H
#define QUARKTEX_ASTC_H

#include <stddef.h>
#include <stdint.h>

/*
 * ASTC's LDR profile, 2D blocks (GL_KHR_texture_compression_astc_ldr),
 * decoded to 8-bit RGBA: for hosts whose OpenGL has no ASTC (NVIDIA's and
 * AMD's desktop drivers; Intel's has it). Written from the format's
 * description in the Khronos Data Format Specification.
 */
namespace astc {
	// Whether format is one of GL_COMPRESSED_(RGBA|SRGB8_ALPHA8)_ASTC_*_KHR;
	// gives its block's size and whether it is an sRGB one.
	bool format(uint32_t format, int& blockWidth, int& blockHeight, bool& srgb);

	// The bytes a width x height image takes.
	size_t imageSize(int width, int height, int blockWidth, int blockHeight);

	// Decodes one 16-byte block into blockWidth * blockHeight RGBA texels,
	// row by row. What the profile does not allow (reserved encodings, HDR
	// colours) becomes opaque magenta, as the specification asks.
	void decodeBlock(const uint8_t* block, int blockWidth, int blockHeight, bool srgb, uint8_t* texels);

	// Decodes an image into width * height tightly packed RGBA texels.
	void decodeImage(const uint8_t* data, int width, int height, int blockWidth, int blockHeight, bool srgb, uint8_t* texels);
}

#endif
