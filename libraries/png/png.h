
/*
 *   Header [png.h]
 */

#ifndef PNG_HEADER_GUARD
#define PNG_HEADER_GUARD

/*
 * 
 * Images are stored contiguously in memory such that the index of an indiviual pixel can be calculated using the expression "(ypos * width) + xpos".
 * An individual pixel is stored in memory as a single 32-bit unsigned integer in the form "0xAABBGGRR".
 * The pixel positioned at the image's coordinate origion (where xpos = 0 and ypos = 0) is located in the image's top left corner.
 * The +Y axis grows downward, towards the bottom of the image.
 * The +X axis grows to the right, towards the right-hand side of the image.
 * 
 */

#include <stddef.h>
#include <stdint.h>

#ifndef PNG_MAXIMUM_SIZE
#define PNG_MAXIMUM_SIZE ((size_t)1073741824u)
#endif

enum : int {
	PNG_SUCCESS = 0,
	PNG_OUT_OF_MEMORY,
	PNG_INVALID_ARGUMENT,
	PNG_IMAGE_TOO_LARGE,
	PNG_FILE_OPEN_FAILED,
	PNG_FILE_READ_FAILED,
	PNG_FILE_WRITE_FAILED,
	PNG_UNEXPECTED_END_OF_FILE,
	PNG_INVALID_SIGNATURE,
	PNG_INVALID_CHUNK,
	PNG_CRC_MISMATCH,
	PNG_INVALID_CHUNK_ORDER,
	PNG_UNSUPPORTED_CRITICAL_CHUNK,
	PNG_INVALID_HEADER,
	PNG_INVALID_PALETTE,
	PNG_INVALID_TRANSPARENCY,
	PNG_INVALID_ZLIB_HEADER,
	PNG_INVALID_DEFLATE_DATA,
	PNG_ADLER32_MISMATCH,
	PNG_IMAGE_DATA_SIZE_MISMATCH,
	PNG_INVALID_FILTER_TYPE,
	PNG_PALETTE_INDEX_OUT_OF_RANGE,
};

[[nodiscard]] int png_decode(const char* path, uint32_t* out_width, uint32_t* out_height, uint32_t** out_pixels); // Caller is responsible for freeing the returned pixels. Do so by passing the returned pixels to "png_free()".
[[nodiscard]] int png_encode(const char* path, uint32_t width, uint32_t height, const uint32_t* pixels);
              void png_free(uint32_t* pixels);
[[nodiscard]] const char* png_error(int status);

#endif /* PNG_HEADER_GUARD */

struct Pixel {
	uint8_t a, b, g, r;
};