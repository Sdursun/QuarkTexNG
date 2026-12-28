#include "astc.h"
#include <string.h>

namespace {
	// A range of integers as the bounded integer sequence encoding has it:
	// values of bits bits, times three (a trit) or five (a quint).
	struct Range {
		int levels, bits, trits, quints;
	};
	const Range ranges[] = {
		{2, 1, 0, 0}, {3, 0, 1, 0}, {4, 2, 0, 0}, {5, 0, 0, 1}, {6, 1, 1, 0}, {8, 3, 0, 0}, {10, 1, 0, 1}, {12, 2, 1, 0},
		{16, 4, 0, 0}, {20, 2, 0, 1}, {24, 3, 1, 0}, {32, 5, 0, 0}, {40, 3, 0, 1}, {48, 4, 1, 0}, {64, 6, 0, 0}, {80, 4, 0, 1},
		{96, 5, 1, 0}, {128, 7, 0, 0}, {160, 5, 0, 1}, {192, 6, 1, 0}, {256, 8, 0, 0}
	};
	const int rangeCount = sizeof(ranges) / sizeof(ranges[0]);

	int sequenceBits(int count, const Range& r) {
		int bits = count * r.bits;
		if (r.trits) bits += (8 * count + 4) / 5;
		if (r.quints) bits += (7 * count + 2) / 3;
		return bits;
	}

	// The block's bits, or (reversed) those from its end backwards, which is
	// how the weights are stored; bits past the end of the sequence read as 0.
	struct Reader {
		const uint8_t* block;
		int at, end;
		bool reversed;
		int read(int count) {
			int value = 0;
			for (int i = 0; i < count; ++i, ++at) {
				if (at >= end) continue;
				int b = reversed ? 127 - at : at;
				value |= ((block[b >> 3] >> (b & 7)) & 1) << i;
			}
			return value;
		}
	};

	int field(const uint8_t* block, int at, int count) {
		Reader r = {block, at, 128, false};
		return r.read(count);
	}

	struct Value {
		int bits, digit; // digit: the trit or quint
	};

	void decodeTrits(int t, int* out) {
		int c;
		if (((t >> 2) & 7) == 7) {
			c = ((t >> 5) << 2) | (t & 3);
			out[4] = out[3] = 2;
		}
		else {
			c = t & 31;
			if (((t >> 5) & 3) == 3) {
				out[4] = 2;
				out[3] = (t >> 7) & 1;
			}
			else {
				out[4] = (t >> 7) & 1;
				out[3] = (t >> 5) & 3;
			}
		}
		if ((c & 3) == 3) {
			out[2] = 2;
			out[1] = (c >> 4) & 1;
			out[0] = (((c >> 3) & 1) << 1) | (((c >> 2) & 1) & ~((c >> 3) & 1));
		}
		else if (((c >> 2) & 3) == 3) {
			out[2] = 2;
			out[1] = 2;
			out[0] = c & 3;
		}
		else {
			out[2] = (c >> 4) & 1;
			out[1] = (c >> 2) & 3;
			out[0] = (((c >> 1) & 1) << 1) | ((c & 1) & ~((c >> 1) & 1));
		}
	}

	void decodeQuints(int q, int* out) {
		if (((q >> 1) & 3) == 3 && ((q >> 5) & 3) == 0) {
			int q0 = q & 1;
			out[2] = (q0 << 2) | ((((q >> 4) & 1) & ~q0) << 1) | (((q >> 3) & 1) & ~q0);
			out[1] = out[0] = 4;
			return;
		}
		int c;
		if (((q >> 1) & 3) == 3) {
			out[2] = 4;
			c = (((q >> 3) & 3) << 3) | ((~(q >> 5) & 3) << 1) | (q & 1);
		}
		else {
			out[2] = (q >> 5) & 3;
			c = q & 31;
		}
		if ((c & 7) == 5) {
			out[1] = 4;
			out[0] = (c >> 3) & 3;
		}
		else {
			out[1] = (c >> 3) & 3;
			out[0] = c & 7;
		}
	}

	void readSequence(Reader r, int count, const Range& range, Value* out) {
		r.end = r.at + sequenceBits(count, range);
		if (range.trits) {
			for (int i = 0; i < count; i += 5) {
				int m[5], d[5], t;
				m[0] = r.read(range.bits);
				t = r.read(2);
				m[1] = r.read(range.bits);
				t |= r.read(2) << 2;
				m[2] = r.read(range.bits);
				t |= r.read(1) << 4;
				m[3] = r.read(range.bits);
				t |= r.read(2) << 5;
				m[4] = r.read(range.bits);
				t |= r.read(1) << 7;
				decodeTrits(t, d);
				for (int k = 0; k < 5 && i + k < count; ++k) {
					out[i + k].bits = m[k];
					out[i + k].digit = d[k];
				}
			}
		}
		else if (range.quints) {
			for (int i = 0; i < count; i += 3) {
				int m[3], d[3], q;
				m[0] = r.read(range.bits);
				q = r.read(3);
				m[1] = r.read(range.bits);
				q |= r.read(2) << 3;
				m[2] = r.read(range.bits);
				q |= r.read(2) << 5;
				decodeQuints(q, d);
				for (int k = 0; k < 3 && i + k < count; ++k) {
					out[i + k].bits = m[k];
					out[i + k].digit = d[k];
				}
			}
		}
		else {
			for (int i = 0; i < count; ++i) {
				out[i].bits = r.read(range.bits);
				out[i].digit = 0;
			}
		}
	}

	int bit(int v, int n) { return (v >> n) & 1; }

	// value's bits repeated from the top until they fill width bits.
	int replicate(int value, int bits, int width) {
		int out = 0;
		for (int at = width - bits; at > -bits; at -= bits) out |= at >= 0 ? value << at : value >> -at;
		return out;
	}

	// A colour value to 0..255.
	int unquantiseColour(const Value& v, const Range& r) {
		if (!r.trits && !r.quints) return replicate(v.bits, r.bits, 8);
		int m = v.bits, a = bit(m, 0) ? 0x1FF : 0, b = 0, c = 0;
		int n1 = bit(m, 1), n2 = bit(m, 2), n3 = bit(m, 3), n4 = bit(m, 4), n5 = bit(m, 5);
		if (r.trits) {
			switch (r.bits) {
			case 1: c = 204; break;
			case 2: c = 93; b = n1 * 0x116; break;                                  // b000b0bb0
			case 3: c = 44; b = n2 * 0x10A + n1 * 0x085; break;                     // cb000cbcb
			case 4: c = 22; b = n3 * 0x104 + n2 * 0x082 + n1 * 0x041; break;        // dcb000dcb
			case 5: c = 11; b = n4 * 0x102 + n3 * 0x081 + n2 * 0x040 + n1 * 0x020; break; // edcb000ed
			case 6: c = 5; b = n5 * 0x101 + n4 * 0x080 + n3 * 0x040 + n2 * 0x020 + n1 * 0x010; break; // fedcb000f
			}
		}
		else {
			switch (r.bits) {
			case 1: c = 113; break;
			case 2: c = 54; b = n1 * 0x10C; break;                                  // b0000bb00
			case 3: c = 26; b = n2 * 0x105 + n1 * 0x082; break;                     // cb0000cbc
			case 4: c = 13; b = n3 * 0x102 + n2 * 0x081 + n1 * 0x040; break;        // dcb0000dc
			case 5: c = 6; b = n4 * 0x101 + n3 * 0x080 + n2 * 0x040 + n1 * 0x020; break; // edcb0000e
			}
		}
		int t = (v.digit * c + b) ^ a;
		return (a & 0x80) | (t >> 2);
	}

	// A weight to 0..64.
	int unquantiseWeight(const Value& v, const Range& r) {
		int w;
		if (!r.trits && !r.quints) w = replicate(v.bits, r.bits, 6);
		else if (!r.bits) {
			static const int trit[] = {0, 32, 63}, quint[] = {0, 16, 32, 47, 63};
			w = r.trits ? trit[v.digit] : quint[v.digit];
		}
		else {
			int m = v.bits, a = bit(m, 0) ? 0x7F : 0, b = 0, c = 0;
			int n1 = bit(m, 1), n2 = bit(m, 2);
			if (r.trits) {
				switch (r.bits) {
				case 1: c = 50; break;
				case 2: c = 23; b = n1 * 0x45; break;             // b000b0b
				case 3: c = 11; b = n2 * 0x42 + n1 * 0x21; break; // cb000cb
				}
			}
			else {
				switch (r.bits) {
				case 1: c = 28; break;
				case 2: c = 13; b = n1 * 0x42; break;             // b0000b0
				}
			}
			int t = (v.digit * c + b) ^ a;
			w = (a & 0x20) | (t >> 2);
		}
		return w > 32 ? w + 1 : w;
	}

	int clamp(int v) { return v < 0 ? 0 : v > 255 ? 255 : v; }

	void set(int* e, int r, int g, int b, int a) {
		e[0] = clamp(r);
		e[1] = clamp(g);
		e[2] = clamp(b);
		e[3] = clamp(a);
	}
	void setContracted(int* e, int r, int g, int b, int a) { set(e, (r + b) >> 1, (g + b) >> 1, b, a); }

	void transferSigned(int& a, int& b) {
		b = (b >> 1) | (a & 0x80);
		a = (a >> 1) & 0x3F;
		if (a & 0x20) a -= 0x40;
	}

	// A partition's two endpoint colours of its values; false for HDR modes.
	bool endpoints(int mode, int* v, int* e0, int* e1) {
		switch (mode) {
		case 0:
			set(e0, v[0], v[0], v[0], 255);
			set(e1, v[1], v[1], v[1], 255);
			return true;
		case 1: {
			int l0 = (v[0] >> 2) | (v[1] & 0xC0), l1 = l0 + (v[1] & 0x3F);
			set(e0, l0, l0, l0, 255);
			set(e1, l1, l1, l1, 255);
			return true;
		}
		case 4:
			set(e0, v[0], v[0], v[0], v[2]);
			set(e1, v[1], v[1], v[1], v[3]);
			return true;
		case 5:
			transferSigned(v[1], v[0]);
			transferSigned(v[3], v[2]);
			set(e0, v[0], v[0], v[0], v[2]);
			set(e1, v[0] + v[1], v[0] + v[1], v[0] + v[1], v[2] + v[3]);
			return true;
		case 6: case 10:
			set(e0, (v[0] * v[3]) >> 8, (v[1] * v[3]) >> 8, (v[2] * v[3]) >> 8, mode == 10 ? v[4] : 255);
			set(e1, v[0], v[1], v[2], mode == 10 ? v[5] : 255);
			return true;
		case 8: case 12: {
			int a0 = mode == 12 ? v[6] : 255, a1 = mode == 12 ? v[7] : 255;
			if (v[1] + v[3] + v[5] >= v[0] + v[2] + v[4]) {
				set(e0, v[0], v[2], v[4], a0);
				set(e1, v[1], v[3], v[5], a1);
			}
			else {
				setContracted(e0, v[1], v[3], v[5], a1);
				setContracted(e1, v[0], v[2], v[4], a0);
			}
			return true;
		}
		case 9: case 13: {
			transferSigned(v[1], v[0]);
			transferSigned(v[3], v[2]);
			transferSigned(v[5], v[4]);
			int a0 = 255, a1 = 255;
			if (mode == 13) {
				transferSigned(v[7], v[6]);
				a0 = v[6];
				a1 = v[6] + v[7];
			}
			if (v[1] + v[3] + v[5] >= 0) {
				set(e0, v[0], v[2], v[4], a0);
				set(e1, v[0] + v[1], v[2] + v[3], v[4] + v[5], a1);
			}
			else {
				setContracted(e0, v[0] + v[1], v[2] + v[3], v[4] + v[5], a1);
				setContracted(e1, v[0], v[2], v[4], a0);
			}
			return true;
		}
		}
		return false;
	}

	uint32_t hash52(uint32_t p) {
		p ^= p >> 15;
		p -= p << 17;
		p += p << 7;
		p += p << 4;
		p ^= p >> 5;
		p += p << 16;
		p ^= p >> 7;
		p ^= p >> 3;
		p ^= p << 6;
		p ^= p >> 17;
		return p;
	}

	int selectPartition(int seed, int x, int y, int count, bool small) {
		if (count == 1) return 0;
		if (small) {
			x <<= 1;
			y <<= 1;
		}
		seed += (count - 1) * 1024;
		uint32_t r = hash52(static_cast<uint32_t>(seed));
		// The z terms (seeds 9 to 12) are not needed in 2D.
		int s[8];
		for (int i = 0; i < 8; ++i) {
			s[i] = static_cast<int>((r >> (4 * i)) & 15);
			s[i] *= s[i];
		}
		int first, second;
		if (seed & 1) {
			first = seed & 2 ? 4 : 5;
			second = count == 3 ? 6 : 5;
		}
		else {
			first = count == 3 ? 6 : 5;
			second = seed & 2 ? 4 : 5;
		}
		for (int i = 0; i < 8; ++i) s[i] >>= i & 1 ? second : first;
		int a = (s[0] * x + s[1] * y + static_cast<int>(r >> 14)) & 63;
		int b = (s[2] * x + s[3] * y + static_cast<int>(r >> 10)) & 63;
		int c = (s[4] * x + s[5] * y + static_cast<int>(r >> 6)) & 63;
		int d = (s[6] * x + s[7] * y + static_cast<int>(r >> 2)) & 63;
		if (count < 4) d = 0;
		if (count < 3) c = 0;
		if (a >= b && a >= c && a >= d) return 0;
		if (b >= c && b >= d) return 1;
		return c >= d ? 2 : 3;
	}

	void magenta(uint8_t* p) {
		p[0] = p[2] = p[3] = 255;
		p[1] = 0;
	}

	// The weight grid and weight range of a block mode; false if reserved.
	bool blockMode(int mode, int& width, int& height, bool& dual, int& range) {
		int r, a = (mode >> 5) & 3, b = (mode >> 7) & 3, high = bit(mode, 9);
		dual = bit(mode, 10) != 0;
		if (mode & 3) {
			r = ((mode & 3) << 1) | bit(mode, 4);
			switch ((mode >> 2) & 3) {
			case 0: width = b + 4; height = a + 2; break;
			case 1: width = b + 8; height = a + 2; break;
			case 2: width = a + 2; height = b + 8; break;
			default:
				if (b & 2) {
					width = (b & 1) + 2;
					height = a + 2;
				}
				else {
					width = a + 2;
					height = (b & 1) + 6;
				}
			}
		}
		else {
			r = (((mode >> 2) & 3) << 1) | bit(mode, 4);
			if (!((mode >> 2) & 3)) return false;
			switch (b) {
			case 0: width = 12; height = a + 2; break;
			case 1: width = a + 2; height = 12; break;
			case 2:
				width = a + 6;
				height = ((mode >> 9) & 3) + 6;
				dual = false;
				high = 0;
				break;
			default:
				if (a == 0) {
					width = 6;
					height = 10;
				}
				else if (a == 1) {
					width = 10;
					height = 6;
				}
				else return false;
			}
		}
		if (r < 2) return false;
		range = r - 2 + (high ? 6 : 0); // ranges[]: 2 to 8 levels, then 10 to 32
		return true;
	}

	bool voidExtent(const uint8_t* block, int texels, uint8_t* out) {
		if (bit(field(block, 0, 12), 9) || field(block, 10, 2) != 3) return false; // HDR, or reserved
		int s0 = field(block, 12, 13), s1 = field(block, 25, 13), t0 = field(block, 38, 13), t1 = field(block, 51, 13);
		if (!(s0 == 8191 && s1 == 8191 && t0 == 8191 && t1 == 8191) && (s0 >= s1 || t0 >= t1)) return false;
		for (int i = 0; i < texels; ++i)
			for (int k = 0; k < 4; ++k) out[4 * i + k] = block[9 + 2 * k]; // the high byte of each 16-bit value
		return true;
	}

	bool decode(const uint8_t* block, int blockWidth, int blockHeight, bool srgb, uint8_t* out) {
		int mode = field(block, 0, 11), texels = blockWidth * blockHeight;
		if ((mode & 0x1FF) == 0x1FC) return voidExtent(block, texels, out);

		int gridWidth, gridHeight, weightRange;
		bool dual;
		if (!blockMode(mode, gridWidth, gridHeight, dual, weightRange)) return false;
		int planes = dual ? 2 : 1, weights = gridWidth * gridHeight * planes;
		if (gridWidth > blockWidth || gridHeight > blockHeight || weights > 64) return false;
		int weightBits = sequenceBits(weights, ranges[weightRange]);
		if (weightBits < 24 || weightBits > 96) return false;

		int partitions = field(block, 11, 2) + 1;
		if (partitions == 4 && dual) return false;

		// The endpoint modes, and what is left for the endpoints: from start
		// up to below the weights, the modes' extra bits and the second
		// plane's channel.
		int modes[4], seed = 0, start = 17, below = 128 - weightBits;
		if (partitions == 1) modes[0] = field(block, 13, 4);
		else {
			seed = field(block, 13, 10);
			start = 29;
			int select = field(block, 23, 2), low = field(block, 25, 4);
			if (!select) for (int i = 0; i < partitions; ++i) modes[i] = low;
			else {
				int extra = 3 * partitions - 4;
				below -= extra;
				int all = low | (field(block, below, extra) << 4);
				for (int i = 0; i < partitions; ++i)
					modes[i] = (select - 1 + bit(all, i)) * 4 + ((all >> (partitions + 2 * i)) & 3);
			}
		}
		int channel = -1;
		if (dual) {
			below -= 2;
			channel = field(block, below, 2);
		}
		int values = 0;
		for (int i = 0; i < partitions; ++i) values += ((modes[i] >> 2) + 1) * 2;
		if (values > 18 || below - start < (13 * values + 4) / 5) return false;
		int colourRange = rangeCount - 1;
		while (colourRange > 0 && sequenceBits(values, ranges[colourRange]) > below - start) --colourRange;

		Value colour[20], weight[64];
		Reader colourReader = {block, start, 128, false}, weightReader = {block, 0, 128, true};
		readSequence(colourReader, values, ranges[colourRange], colour);
		readSequence(weightReader, weights, ranges[weightRange], weight);
		int v[20], w[64], e[4][2][4], at = 0;
		bool usable[4];
		for (int i = 0; i < values; ++i) v[i] = unquantiseColour(colour[i], ranges[colourRange]);
		for (int i = 0; i < weights; ++i) w[i] = unquantiseWeight(weight[i], ranges[weightRange]);
		for (int i = 0; i < partitions; ++i) {
			usable[i] = endpoints(modes[i], v + at, e[i][0], e[i][1]);
			at += ((modes[i] >> 2) + 1) * 2;
		}

		int scaleX = (1024 + blockWidth / 2) / (blockWidth - 1), scaleY = (1024 + blockHeight / 2) / (blockHeight - 1);
		for (int y = 0; y < blockHeight; ++y)
			for (int x = 0; x < blockWidth; ++x, out += 4) {
				int p = selectPartition(seed, x, y, partitions, texels < 31);
				if (!usable[p]) {
					magenta(out);
					continue;
				}
				// The texel's weight(s), interpolated from the grid.
				int gx = (scaleX * x * (gridWidth - 1) + 32) >> 6, gy = (scaleY * y * (gridHeight - 1) + 32) >> 6;
				int fx = gx & 15, fy = gy & 15, base = (gy >> 4) * gridWidth + (gx >> 4);
				int w11 = (fx * fy + 8) >> 4, w10 = fy - w11, w01 = fx - w11, w00 = 16 - fx - fy + w11;
				int texel[2] = {0, 0};
				for (int k = 0; k < planes; ++k) {
					int sum = 8 + w[base * planes + k] * w00;
					if (w01) sum += w[(base + 1) * planes + k] * w01;
					if (w10) sum += w[(base + gridWidth) * planes + k] * w10;
					if (w11) sum += w[(base + gridWidth + 1) * planes + k] * w11;
					texel[k] = sum >> 4;
				}
				for (int k = 0; k < 4; ++k) {
					int c0 = e[p][0][k], c1 = e[p][1][k], f = texel[k == channel ? 1 : 0];
					c0 = (c0 << 8) | (srgb ? 0x80 : c0);
					c1 = (c1 << 8) | (srgb ? 0x80 : c1);
					out[k] = static_cast<uint8_t>(((c0 * (64 - f) + c1 * f + 32) >> 6) >> 8);
				}
			}
		return true;
	}
}

namespace astc {
	bool format(uint32_t format, int& blockWidth, int& blockHeight, bool& srgb) {
		static const uint8_t blocks[][2] = {
			{4, 4}, {5, 4}, {5, 5}, {6, 5}, {6, 6}, {8, 5}, {8, 6}, {8, 8}, {10, 5}, {10, 6}, {10, 8}, {10, 10}, {12, 10}, {12, 12}
		};
		srgb = format >= 0x93D0;
		uint32_t i = format - (srgb ? 0x93D0 : 0x93B0);
		if (i >= sizeof(blocks) / sizeof(blocks[0])) return false;
		blockWidth = blocks[i][0];
		blockHeight = blocks[i][1];
		return true;
	}

	size_t imageSize(int width, int height, int blockWidth, int blockHeight) {
		if (width <= 0 || height <= 0) return 0;
		return static_cast<size_t>((width + blockWidth - 1) / blockWidth) * ((height + blockHeight - 1) / blockHeight) * 16;
	}

	void decodeBlock(const uint8_t* block, int blockWidth, int blockHeight, bool srgb, uint8_t* texels) {
		if (decode(block, blockWidth, blockHeight, srgb, texels)) return;
		for (int i = 0; i < blockWidth * blockHeight; ++i) magenta(texels + 4 * i);
	}

	void decodeImage(const uint8_t* data, int width, int height, int blockWidth, int blockHeight, bool srgb, uint8_t* texels) {
		uint8_t block[12 * 12 * 4];
		for (int y = 0; y < height; y += blockHeight)
			for (int x = 0; x < width; x += blockWidth, data += 16) {
				decodeBlock(data, blockWidth, blockHeight, srgb, block);
				int columns = width - x < blockWidth ? width - x : blockWidth, rows = height - y < blockHeight ? height - y : blockHeight;
				for (int row = 0; row < rows; ++row)
					memcpy(texels + (static_cast<size_t>(y + row) * width + x) * 4, block + row * blockWidth * 4, static_cast<size_t>(columns) * 4);
			}
	}
}
