#include <cstring>
#include <cstdint>

long MakeRGBABMP(uint8_t *in, int width, int height, uint8_t *out, bool hasAlpha = false) {
	long header_size = hasAlpha ? 70 : 54;
	long data_size = width * height * 4;
	long size = header_size + data_size;
	if (out) {
		long offset = 0;
		*(uint16_t*) out = 0x4D42; // 'BM'
		*(uint32_t*) (out + (offset += 2)) = size;
		*(uint32_t*) (out + (offset += 4)) = 0; // reserved
		*(uint32_t*) (out + (offset += 4)) = header_size;
		offset += 4;
		*(uint32_t*) (out + offset) = header_size - offset;
		*(uint32_t*) (out + (offset += 4)) = width;
		*(uint32_t*) (out + (offset += 4)) = -height; // https://stackoverflow.com/questions/26144955
		*(uint16_t*) (out + (offset += 4)) = 1; // biPlanes
		*(uint16_t*) (out + (offset += 2)) = 32; // BPP
		*(uint32_t*) (out + (offset += 2)) = hasAlpha ? 3 : 0; // BI_BITFIELDS / BI_RGB
		*(uint32_t*) (out + (offset += 4)) = data_size;
		*(uint32_t*) (out + (offset += 4)) = 2835; // biXPelsPerMeter
		*(uint32_t*) (out + (offset += 4)) = 2835; // biYPelsPerMeter
		*(uint32_t*) (out + (offset += 4)) = 0; // biClrUsed
		*(uint32_t*) (out + (offset += 4)) = 0; // biClrImportant
		if (hasAlpha) {
			*(uint32_t*) (out + (offset += 4)) = 0x00FF0000; // red
			*(uint32_t*) (out + (offset += 4)) = 0x0000FF00; // green
			*(uint32_t*) (out + (offset += 4)) = 0x000000FF; // blue
			*(uint32_t*) (out + (offset += 4)) = 0xFF000000; // alpha
		}
		memmove(out + offset + 4, in, data_size);
	}
	return size;
}
