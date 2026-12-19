
/*
 *   Source [png.c]
 */

#include "png.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

static constexpr uint32_t PNG_MAX_DIMENSION        = 0x7FFFFFFFu;
static constexpr uint32_t PNG_MAX_CHUNK_LENGTH     = 0x7FFFFFFFu;

static constexpr uint32_t PNG_COLOR_GRAY           = 0u;
static constexpr uint32_t PNG_COLOR_RGB            = 2u;
static constexpr uint32_t PNG_COLOR_PALETTE        = 3u;
static constexpr uint32_t PNG_COLOR_GRAY_ALPHA     = 4u;
static constexpr uint32_t PNG_COLOR_RGBA           = 6u;

static constexpr uint32_t PNG_READ_BUFFER_SIZE     = 65536u;
static constexpr uint32_t PNG_IDAT_CHUNK_SIZE      = 65536u;

static constexpr uint32_t PNG_HUFFMAN_MAX_BITS     = 15u;
static constexpr uint32_t PNG_HUFFMAN_MAX_SYMBOLS  = 288u;
static constexpr uint32_t PNG_HUFFMAN_FAST_BITS    = 10u;
static constexpr uint32_t PNG_HUFFMAN_FAST_SIZE    = (1u << PNG_HUFFMAN_FAST_BITS);

static constexpr uint32_t PNG_WINDOW_SIZE          = 32768u;
static constexpr uint32_t PNG_WINDOW_MASK          = (PNG_WINDOW_SIZE - 1u);
static constexpr uint32_t PNG_HASH_BITS            = 15u;
static constexpr uint32_t PNG_HASH_SIZE            = (1u << PNG_HASH_BITS);

static constexpr uint32_t PNG_MIN_MATCH            = 3u;
static constexpr uint32_t PNG_MAX_MATCH            = 258u;
static constexpr uint32_t PNG_MAX_CHAIN            = 128u;
static constexpr uint32_t PNG_NICE_MATCH           = 128u;
static constexpr uint32_t PNG_LAZY_LIMIT           = 32u;
static constexpr uint32_t PNG_TOO_FAR              = 4096u;
static constexpr uint32_t PNG_BLOCK_SYMBOLS        = 32768u;
static constexpr uint32_t PNG_LITLEN_CODES         = 286u;
static constexpr uint32_t PNG_DIST_CODES           = 30u;
static constexpr uint32_t PNG_CODELEN_CODES        = 19u;

static constexpr uint32_t png_crc_table[256] = {
	0x00000000u, 0x77073096u, 0xEE0E612Cu, 0x990951BAu, 0x076DC419u, 0x706AF48Fu,
	0xE963A535u, 0x9E6495A3u, 0x0EDB8832u, 0x79DCB8A4u, 0xE0D5E91Eu, 0x97D2D988u,
	0x09B64C2Bu, 0x7EB17CBDu, 0xE7B82D07u, 0x90BF1D91u, 0x1DB71064u, 0x6AB020F2u,
	0xF3B97148u, 0x84BE41DEu, 0x1ADAD47Du, 0x6DDDE4EBu, 0xF4D4B551u, 0x83D385C7u,
	0x136C9856u, 0x646BA8C0u, 0xFD62F97Au, 0x8A65C9ECu, 0x14015C4Fu, 0x63066CD9u,
	0xFA0F3D63u, 0x8D080DF5u, 0x3B6E20C8u, 0x4C69105Eu, 0xD56041E4u, 0xA2677172u,
	0x3C03E4D1u, 0x4B04D447u, 0xD20D85FDu, 0xA50AB56Bu, 0x35B5A8FAu, 0x42B2986Cu,
	0xDBBBC9D6u, 0xACBCF940u, 0x32D86CE3u, 0x45DF5C75u, 0xDCD60DCFu, 0xABD13D59u,
	0x26D930ACu, 0x51DE003Au, 0xC8D75180u, 0xBFD06116u, 0x21B4F4B5u, 0x56B3C423u,
	0xCFBA9599u, 0xB8BDA50Fu, 0x2802B89Eu, 0x5F058808u, 0xC60CD9B2u, 0xB10BE924u,
	0x2F6F7C87u, 0x58684C11u, 0xC1611DABu, 0xB6662D3Du, 0x76DC4190u, 0x01DB7106u,
	0x98D220BCu, 0xEFD5102Au, 0x71B18589u, 0x06B6B51Fu, 0x9FBFE4A5u, 0xE8B8D433u,
	0x7807C9A2u, 0x0F00F934u, 0x9609A88Eu, 0xE10E9818u, 0x7F6A0DBBu, 0x086D3D2Du,
	0x91646C97u, 0xE6635C01u, 0x6B6B51F4u, 0x1C6C6162u, 0x856530D8u, 0xF262004Eu,
	0x6C0695EDu, 0x1B01A57Bu, 0x8208F4C1u, 0xF50FC457u, 0x65B0D9C6u, 0x12B7E950u,
	0x8BBEB8EAu, 0xFCB9887Cu, 0x62DD1DDFu, 0x15DA2D49u, 0x8CD37CF3u, 0xFBD44C65u,
	0x4DB26158u, 0x3AB551CEu, 0xA3BC0074u, 0xD4BB30E2u, 0x4ADFA541u, 0x3DD895D7u,
	0xA4D1C46Du, 0xD3D6F4FBu, 0x4369E96Au, 0x346ED9FCu, 0xAD678846u, 0xDA60B8D0u,
	0x44042D73u, 0x33031DE5u, 0xAA0A4C5Fu, 0xDD0D7CC9u, 0x5005713Cu, 0x270241AAu,
	0xBE0B1010u, 0xC90C2086u, 0x5768B525u, 0x206F85B3u, 0xB966D409u, 0xCE61E49Fu,
	0x5EDEF90Eu, 0x29D9C998u, 0xB0D09822u, 0xC7D7A8B4u, 0x59B33D17u, 0x2EB40D81u,
	0xB7BD5C3Bu, 0xC0BA6CADu, 0xEDB88320u, 0x9ABFB3B6u, 0x03B6E20Cu, 0x74B1D29Au,
	0xEAD54739u, 0x9DD277AFu, 0x04DB2615u, 0x73DC1683u, 0xE3630B12u, 0x94643B84u,
	0x0D6D6A3Eu, 0x7A6A5AA8u, 0xE40ECF0Bu, 0x9309FF9Du, 0x0A00AE27u, 0x7D079EB1u,
	0xF00F9344u, 0x8708A3D2u, 0x1E01F268u, 0x6906C2FEu, 0xF762575Du, 0x806567CBu,
	0x196C3671u, 0x6E6B06E7u, 0xFED41B76u, 0x89D32BE0u, 0x10DA7A5Au, 0x67DD4ACCu,
	0xF9B9DF6Fu, 0x8EBEEFF9u, 0x17B7BE43u, 0x60B08ED5u, 0xD6D6A3E8u, 0xA1D1937Eu,
	0x38D8C2C4u, 0x4FDFF252u, 0xD1BB67F1u, 0xA6BC5767u, 0x3FB506DDu, 0x48B2364Bu,
	0xD80D2BDAu, 0xAF0A1B4Cu, 0x36034AF6u, 0x41047A60u, 0xDF60EFC3u, 0xA867DF55u,
	0x316E8EEFu, 0x4669BE79u, 0xCB61B38Cu, 0xBC66831Au, 0x256FD2A0u, 0x5268E236u,
	0xCC0C7795u, 0xBB0B4703u, 0x220216B9u, 0x5505262Fu, 0xC5BA3BBEu, 0xB2BD0B28u,
	0x2BB45A92u, 0x5CB36A04u, 0xC2D7FFA7u, 0xB5D0CF31u, 0x2CD99E8Bu, 0x5BDEAE1Du,
	0x9B64C2B0u, 0xEC63F226u, 0x756AA39Cu, 0x026D930Au, 0x9C0906A9u, 0xEB0E363Fu,
	0x72076785u, 0x05005713u, 0x95BF4A82u, 0xE2B87A14u, 0x7BB12BAEu, 0x0CB61B38u,
	0x92D28E9Bu, 0xE5D5BE0Du, 0x7CDCEFB7u, 0x0BDBDF21u, 0x86D3D2D4u, 0xF1D4E242u,
	0x68DDB3F8u, 0x1FDA836Eu, 0x81BE16CDu, 0xF6B9265Bu, 0x6FB077E1u, 0x18B74777u,
	0x88085AE6u, 0xFF0F6A70u, 0x66063BCAu, 0x11010B5Cu, 0x8F659EFFu, 0xF862AE69u,
	0x616BFFD3u, 0x166CCF45u, 0xA00AE278u, 0xD70DD2EEu, 0x4E048354u, 0x3903B3C2u,
	0xA7672661u, 0xD06016F7u, 0x4969474Du, 0x3E6E77DBu, 0xAED16A4Au, 0xD9D65ADCu,
	0x40DF0B66u, 0x37D83BF0u, 0xA9BCAE53u, 0xDEBB9EC5u, 0x47B2CF7Fu, 0x30B5FFE9u,
	0xBDBDF21Cu, 0xCABAC28Au, 0x53B39330u, 0x24B4A3A6u, 0xBAD03605u, 0xCDD70693u,
	0x54DE5729u, 0x23D967BFu, 0xB3667A2Eu, 0xC4614AB8u, 0x5D681B02u, 0x2A6F2B94u,
	0xB40BBE37u, 0xC30C8EA1u, 0x5A05DF1Bu, 0x2D02EF8Du,
};

static constexpr uint8_t  png_signature[8]      = { 137, 80, 78, 71, 13, 10, 26, 10 };
static constexpr uint16_t png_length_base[29]   = { 3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258 };
static constexpr uint8_t  png_length_extra[29]  = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0 };
static constexpr uint16_t png_dist_base[30]     = { 1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577 };
static constexpr uint8_t  png_dist_extra[30]    = { 0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13 };
static constexpr uint8_t  png_codelen_order[19] = { 16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15 };

static constexpr uint8_t png_adam7_x0[7] = { 0, 4, 0, 2, 0, 1, 0 };
static constexpr uint8_t png_adam7_y0[7] = { 0, 0, 4, 0, 2, 0, 1 };
static constexpr uint8_t png_adam7_dx[7] = { 8, 8, 4, 4, 2, 2, 1 };
static constexpr uint8_t png_adam7_dy[7] = { 8, 8, 8, 4, 4, 2, 2 };

typedef struct {
	uint16_t fast[PNG_HUFFMAN_FAST_SIZE];
	uint16_t count[PNG_HUFFMAN_MAX_BITS + 1];
	uint16_t symbol[PNG_HUFFMAN_MAX_SYMBOLS];
} png_huffman;

typedef struct {
	FILE* file;
	int read_status;
	uint32_t chunk_length;
	uint32_t chunk_remaining;
	uint32_t chunk_crc;
	uint8_t chunk_type[4];
	int have_pending_chunk;
	int idat_exhausted;
	const uint8_t* in;
	const uint8_t* in_end;
	uint64_t bit_buffer;
	unsigned bit_count;
	unsigned pad_bits;
	uint8_t* out;
	size_t out_size;
	size_t out_pos;
	png_huffman literal;
	png_huffman distance;
	png_huffman codelen;
	uint32_t width;
	uint32_t height;
	unsigned bit_depth;
	unsigned color_type;
	unsigned interlace;
	unsigned channels;
	uint32_t palette[256];
	unsigned palette_count;
	int has_trns;
	uint16_t trns[3];
	uint8_t buffer[PNG_READ_BUFFER_SIZE];
} png_decoder;

typedef struct {
	uint8_t* data;
	size_t size;
	size_t capacity;
	uint64_t bit_buffer;
	unsigned bit_count;
	int status;
} png_writer;

typedef struct {
	const uint8_t* input;
	size_t input_size;
	size_t* head;
	size_t* prev;
	uint16_t* sym_litlen;
	uint16_t* sym_dist;
	size_t sym_count;
	size_t block_start;
	uint8_t length_code[PNG_MAX_MATCH + 1];
	uint8_t fixed_lit_len[288];
	uint16_t fixed_lit_code[288];
	uint8_t fixed_dist_len[32];
	uint16_t fixed_dist_code[32];
	png_writer out;
} png_deflater;

static uint32_t png_read_u32(const uint8_t*);
static void     png_write_u32(uint8_t*, uint32_t);
static uint32_t png_crc_update(uint32_t, const uint8_t*, size_t);
static uint32_t png_adler32(const uint8_t*, size_t);
static int      png_pixel_buffer_size(uint32_t, uint32_t, size_t*);
static int      png_checked_mul(uint64_t, uint64_t, uint64_t*);
static FILE*    png_open_file(const char*, const char*);
static void     png_remove_file(const char*);
static unsigned png_reverse_bits(unsigned, unsigned);
static int      png_paeth(int, int, int);
static void     png_get_pass(unsigned, unsigned, uint32_t, uint32_t, uint32_t*, uint32_t*, uint32_t*, uint32_t*, uint32_t*, uint32_t*);
static int      png_decode_file(png_decoder*, uint32_t**);
static int      png_read_exact(FILE*, void*, size_t);
static int      png_chunk_begin(png_decoder*);
static int      png_chunk_read(png_decoder*, uint8_t*, uint32_t);
static int      png_chunk_end(png_decoder*);
static int      png_chunk_is(const png_decoder*, const char*);
static int      png_handle_ihdr(png_decoder*);
static int      png_handle_plte(png_decoder*);
static int      png_handle_trns(png_decoder*);
static int      png_decode_image_data(png_decoder*, uint32_t**);
static int      png_idat_refill(png_decoder*);
static void     png_bits_refill(png_decoder*);
static uint32_t png_get_bits(png_decoder*, unsigned);
static int      png_bits_overrun(const png_decoder*);
static int      png_huffman_build(png_huffman*, const uint8_t*, unsigned, int);
static int      png_huffman_decode(png_decoder*, const png_huffman*);
static int      png_inflate(png_decoder*);
static int      png_inflate_stored(png_decoder*);
static int      png_inflate_fixed_tables(png_decoder*);
static int      png_inflate_dynamic_tables(png_decoder*);
static int      png_inflate_codes(png_decoder*);
static int      png_reconstruct(const png_decoder*, uint32_t*);
static int      png_unfilter_row(uint8_t*, const uint8_t*, size_t, size_t, unsigned);
static int      png_convert_row(const png_decoder*, const uint8_t*, uint32_t, uint32_t*, uint32_t);
static int      png_filter_image(const uint32_t*, uint32_t, uint32_t, uint8_t*);
static int      png_deflate(const uint8_t*, size_t, png_writer*);
static void     png_deflate_insert(const png_deflater*, size_t);
static unsigned png_deflate_find(const png_deflater*, size_t, size_t*);
static void     png_deflate_flush_block(png_deflater*, size_t, int);
static void     png_deflate_write_symbols(png_deflater*, const uint16_t*, const uint8_t*, const uint16_t*, const uint8_t*);
static unsigned png_dist_code(unsigned);
static void     png_build_lengths(const uint32_t*, unsigned, unsigned, uint8_t*);
static void     png_minimum_redundancy(uint32_t*, int);
static void     png_build_codes(const uint8_t*, unsigned, uint16_t*);
static unsigned png_rle_lengths(const uint8_t*, unsigned, uint8_t*, uint8_t*);
static int      png_writer_reserve(png_writer*, size_t);
static void     png_writer_bytes(png_writer*, const uint8_t*, size_t);
static void     png_put_bits(png_writer*, uint32_t, unsigned);
static void     png_writer_align(png_writer* w);
static int      png_write_chunk(FILE*, const char*, const uint8_t*, uint32_t);
static int      png_write_file(FILE*, uint32_t, uint32_t, const uint8_t*, size_t);

/*
 *   API
 */

int png_decode(const char* path, uint32_t* out_width, uint32_t* out_height, uint32_t** out_pixels)
{
	png_decoder* d = nullptr;
	uint32_t* pixels = nullptr;
	int status = 0;
	
	if (out_width) {
		*out_width = 0;
	}
	
	if (out_height) {
		*out_height = 0;
	}
	
	if (out_pixels) {
		*out_pixels = nullptr;
	}
	
	if (!path || !out_width || !out_height || !out_pixels) {
		return PNG_INVALID_ARGUMENT;
	}
	
	d = (png_decoder*)calloc(1, sizeof(*d));
	
	if (!d) {
		return PNG_OUT_OF_MEMORY;
	}
	
	d->file = png_open_file(path, "rb");
	
	if (!d->file) {
		free(d);
		return PNG_FILE_OPEN_FAILED;
	}
	
	status = png_decode_file(d, &pixels);
	fclose(d->file);
	free(d->out);
	
	if (status == PNG_SUCCESS) {
		*out_width = d->width;
		*out_height = d->height;
		*out_pixels = pixels;
	}
	
	else {
		free(pixels);
	}
	
	free(d);
	return status;
}

int png_encode(const char* path, const uint32_t width, const uint32_t height, const uint32_t* pixels)
{
	size_t pixel_bytes = 0;
	uint64_t filtered_size64 = 0;
	uint8_t* filtered = nullptr;
	png_writer compressed = {};
	FILE* file = nullptr;
	int status = 0;
	
	if (!path || !pixels || width == 0 || height == 0) {
		return PNG_INVALID_ARGUMENT;
	}
	
	status = png_pixel_buffer_size(width, height, &pixel_bytes);
	
	if (status != PNG_SUCCESS) {
		return status;
	}
	
	if (!png_checked_mul((uint64_t)width * 4u + 1u, height, &filtered_size64)) {
		return PNG_IMAGE_TOO_LARGE;
	}
	
	#if SIZE_MAX < UINT64_MAX
	if (filtered_size64 > (uint64_t)SIZE_MAX) {
		return PNG_IMAGE_TOO_LARGE;
	}
	#endif
	
	filtered = (uint8_t*)malloc((size_t)filtered_size64);
	
	if (!filtered) {
		return PNG_OUT_OF_MEMORY;
	}
	
	status = png_filter_image(pixels, width, height, filtered);
	
	if (status == PNG_SUCCESS) {
		status = png_deflate(filtered, (size_t)filtered_size64, &compressed);
	}
	
	free(filtered);
	
	if (status != PNG_SUCCESS) {
		return status;
	}
	
	file = png_open_file(path, "wb");
	
	if (!file) {
		free(compressed.data);
		return PNG_FILE_OPEN_FAILED;
	}
	
	status = png_write_file(file, width, height, compressed.data, compressed.size);
	free(compressed.data);
	
	if (fclose(file) != 0 && status == PNG_SUCCESS) {
		status = PNG_FILE_WRITE_FAILED;
	}
	
	if (status != PNG_SUCCESS) {
		png_remove_file(path);
	}
	
	return status;
}

void png_free(uint32_t* pixels)
{
	free(pixels);
}

const char* png_error(const int status)
{
	switch (status) {
		case (PNG_SUCCESS):                    { return "success";                               } break;
		case (PNG_OUT_OF_MEMORY):              { return "out of memory";                         } break;
		case (PNG_INVALID_ARGUMENT):           { return "invalid argument";                      } break;
		case (PNG_IMAGE_TOO_LARGE):            { return "image is too large";                    } break;
		case (PNG_FILE_OPEN_FAILED):           { return "failed to open file";                   } break;
		case (PNG_FILE_READ_FAILED):           { return "failed to read file";                   } break;
		case (PNG_FILE_WRITE_FAILED):          { return "failed to write file";                  } break;
		case (PNG_UNEXPECTED_END_OF_FILE):     { return "unexpected end of file";                } break;
		case (PNG_INVALID_SIGNATURE):          { return "file is not a png";                     } break;
		case (PNG_INVALID_CHUNK):              { return "invalid chunk length or type";          } break;
		case (PNG_CRC_MISMATCH):               { return "chunk checksum mismatch";               } break;
		case (PNG_INVALID_CHUNK_ORDER):        { return "missing or misplaced chunk";            } break;
		case (PNG_UNSUPPORTED_CRITICAL_CHUNK): { return "unsupported critical chunk";            } break;
		case (PNG_INVALID_HEADER):             { return "invalid image header";                  } break;
		case (PNG_INVALID_PALETTE):            { return "invalid or missing palette";            } break;
		case (PNG_INVALID_TRANSPARENCY):       { return "invalid transparency chunk";            } break;
		case (PNG_INVALID_ZLIB_HEADER):        { return "invalid zlib header";                   } break;
		case (PNG_INVALID_DEFLATE_DATA):       { return "corrupt or truncated compressed data";  } break;
		case (PNG_ADLER32_MISMATCH):           { return "compressed data checksum mismatch";     } break;
		case (PNG_IMAGE_DATA_SIZE_MISMATCH):   { return "image data size does not match header"; } break;
		case (PNG_INVALID_FILTER_TYPE):        { return "invalid scanline filter type";          } break;
		case (PNG_PALETTE_INDEX_OUT_OF_RANGE): { return "palette index out of range";            } break;
		default:                               { return "unknown status code";                   } break;
	}
}

/*
 *   Internal
 */

static uint32_t png_read_u32(const uint8_t* p)
{
	return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

static void png_write_u32(uint8_t* p, const uint32_t value)
{
	p[0] = (uint8_t)(value >> 24);
	p[1] = (uint8_t)(value >> 16);
	p[2] = (uint8_t)(value >> 8);
	p[3] = (uint8_t)value;
}

static uint32_t png_crc_update(uint32_t crc, const uint8_t* data, const size_t size)
{
	for (size_t i = 0; i < size; i++) {
		crc = png_crc_table[(crc ^ data[i]) & 0xFFu] ^ (crc >> 8);
	}
	
	return crc;
}

static uint32_t png_adler32(const uint8_t* data, size_t size)
{
	uint32_t a = 1, b = 0;
	
	while (size > 0) {
		size_t block = size < 5552u ? size : 5552u;
		size -= block;
		
		while (block-- > 0) {
			a += *data++;
			b += a;
		}
		
		a %= 65521u;
		b %= 65521u;
	}
	
	return (b << 16) | a;
}

static int png_pixel_buffer_size(const uint32_t width, const uint32_t height, size_t* out_size)
{
	uint64_t bytes = 0;
	
	if (width > PNG_MAX_DIMENSION || height > PNG_MAX_DIMENSION) {
		return PNG_IMAGE_TOO_LARGE;
	}
	
	bytes = (uint64_t)width * (uint64_t)height * 4u;
	
	#if SIZE_MAX < UINT64_MAX
	if (bytes > (uint64_t)SIZE_MAX) {
		return PNG_IMAGE_TOO_LARGE;
	}
	#endif
	
	if (bytes > (uint64_t)(PNG_MAXIMUM_SIZE)) {
		return PNG_IMAGE_TOO_LARGE;
	}
	
	*out_size = (size_t)bytes;
	return PNG_SUCCESS;
}

static int png_checked_mul(const uint64_t a, const uint64_t b, uint64_t* out)
{
	if (a != 0 && b > UINT64_MAX / a) {
		return 0;
	}
	
	*out = a * b;
	return 1;
}

#ifdef _WIN32
static wchar_t* png_wide_path(const char* path)
{
	const int length = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path, -1, nullptr, 0);
	wchar_t* wide_path = nullptr;
	
	if (length <= 0) {
		return nullptr;
	}
	
	wide_path = (wchar_t*)malloc((size_t)length * sizeof(wchar_t));
	
	if (!wide_path) {
		return nullptr;
	}
	
	if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path, -1, wide_path, length) != length) {
		free(wide_path);
		return nullptr;
	}
	
	return wide_path;
}
#endif

static FILE* png_open_file(const char* path, const char* mode)
{
	#ifdef _WIN32
	wchar_t* wide_path = png_wide_path(path);
	FILE* file = nullptr;
	
	if (!wide_path) {
		return nullptr;
	}
	
	file = _wfopen(wide_path, mode[0] == 'w' ? L"wb" : L"rb");
	free(wide_path);
	return file;
	#else
	return fopen(path, mode);
	#endif
}

static void png_remove_file(const char* path)
{
	#ifdef _WIN32
	wchar_t* wide_path = png_wide_path(path);
	
	if (wide_path) {
		_wremove(wide_path);
		free(wide_path);
	}
	#else
	remove(path);
	#endif
}

static unsigned png_reverse_bits(unsigned code, unsigned length)
{
	unsigned result = 0;
	
	while (length-- > 0) {
		result = (result << 1) | (code & 1u);
		code >>= 1;
	}
	
	return result;
}

static int png_paeth(const int a, const int b, const int c)
{
	const int p = a + b - c;
	const int pa = p > a ? p - a : a - p;
	const int pb = p > b ? p - b : b - p;
	const int pc = p > c ? p - c : c - p;
	
	if (pa <= pb && pa <= pc) {
		return a;
	}
	
	if (pb <= pc) {
		return b;
	}
	
	return c;
}

static void png_get_pass(const unsigned interlace, const unsigned pass, const uint32_t width, const uint32_t height, uint32_t* x0, uint32_t* y0, uint32_t* dx, uint32_t* dy, uint32_t* pass_width, uint32_t* pass_height)
{
	if (interlace) {
		*x0 = png_adam7_x0[pass];
		*y0 = png_adam7_y0[pass];
		*dx = png_adam7_dx[pass];
		*dy = png_adam7_dy[pass];
	}
	
	else {
		*x0 = 0;
		*y0 = 0;
		*dx = 1;
		*dy = 1;
	}
	
	*pass_width = width > *x0 ? (width - *x0 + *dx - 1u) / *dx : 0;
	*pass_height = height > *y0 ? (height - *y0 + *dy - 1u) / *dy : 0;
}

static int png_decode_file(png_decoder* d, uint32_t** out_pixels)
{
	uint8_t signature[8] = {};
	int seen_ihdr = 0, seen_plte = 0, seen_trns = 0, seen_idat = 0;
	int status = 0;
	status = png_read_exact(d->file, signature, sizeof(signature));
	
	if (status == PNG_UNEXPECTED_END_OF_FILE) {
		return PNG_INVALID_SIGNATURE;
	}
	
	if (status != PNG_SUCCESS) {
		return status;
	}
	
	if (memcmp(signature, png_signature, sizeof(signature)) != 0) {
		return PNG_INVALID_SIGNATURE;
	}
	
	for (;;) {
		if (!d->have_pending_chunk) {
			status = png_chunk_begin(d);
			
			if (status != PNG_SUCCESS) {
				return status;
			}
		}
		
		d->have_pending_chunk = 0;
		
		if (png_chunk_is(d, "IHDR")) {
			if (seen_ihdr) {
				return PNG_INVALID_CHUNK_ORDER;
			}
			
			seen_ihdr = 1;
			status = png_handle_ihdr(d);
		}
		
		else if (!seen_ihdr) {
			return PNG_INVALID_CHUNK_ORDER;
		}
		
		else if (png_chunk_is(d, "PLTE")) {
			if (seen_plte || seen_trns || seen_idat) {
				return PNG_INVALID_CHUNK_ORDER;
			}
			
			seen_plte = 1;
			status = png_handle_plte(d);
		}
		
		else if (png_chunk_is(d, "tRNS")) {
			if (seen_trns || seen_idat) {
				return PNG_INVALID_CHUNK_ORDER;
			}
			
			if (d->color_type == PNG_COLOR_PALETTE && !seen_plte) {
				return PNG_INVALID_CHUNK_ORDER;
			}
			
			seen_trns = 1;
			status = png_handle_trns(d);
		}
		
		else if (png_chunk_is(d, "IDAT")) {
			if (seen_idat) {
				return PNG_INVALID_CHUNK_ORDER;
			}
			
			if (d->color_type == PNG_COLOR_PALETTE && !seen_plte) {
				return PNG_INVALID_PALETTE;
			}
			
			seen_idat = 1;
			status = png_decode_image_data(d, out_pixels);
		}
		
		else if (png_chunk_is(d, "IEND")) {
			if (!seen_idat) {
				return PNG_INVALID_CHUNK_ORDER;
			}
			
			if (d->chunk_length != 0) {
				return PNG_INVALID_CHUNK;
			}
			
			return png_chunk_end(d);
		}
		
		else {
			if ((d->chunk_type[0] & 0x20u) == 0) {
				return PNG_UNSUPPORTED_CRITICAL_CHUNK;
			}
			
			status = png_chunk_end(d);
		}
		
		if (status != PNG_SUCCESS) {
			return status;
		}
	}
}

static int png_read_exact(FILE* file, void* dst, const size_t size)
{
	if (size == 0) {
		return PNG_SUCCESS;
	}
	
	if (fread(dst, 1, size, file) != size) {
		return ferror(file) ? PNG_FILE_READ_FAILED : PNG_UNEXPECTED_END_OF_FILE;
	}
	
	return PNG_SUCCESS;
}

static int png_chunk_begin(png_decoder* d)
{
	uint8_t header[8] = {};
	unsigned i = 0;
	const int status = png_read_exact(d->file, header, sizeof(header));
	
	if (status != PNG_SUCCESS) {
		return status;
	}
	
	d->chunk_length = png_read_u32(header);
	memcpy(d->chunk_type, header + 4, 4);
	
	if (d->chunk_length > PNG_MAX_CHUNK_LENGTH) {
		return PNG_INVALID_CHUNK;
	}
	
	for (i = 0; i < 4; i++) {
		const uint8_t c = d->chunk_type[i];
		
		if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'))) {
			return PNG_INVALID_CHUNK;
		}
	}
	
	d->chunk_remaining = d->chunk_length;
	d->chunk_crc = png_crc_update(0xFFFFFFFFu, d->chunk_type, 4);
	return PNG_SUCCESS;
}

static int png_chunk_read(png_decoder* d, uint8_t* dst, const uint32_t size)
{
	const int status = png_read_exact(d->file, dst, size);
	
	if (status != PNG_SUCCESS) {
		return status;
	}
	
	d->chunk_crc = png_crc_update(d->chunk_crc, dst, size);
	d->chunk_remaining -= size;
	return PNG_SUCCESS;
}

static int png_chunk_end(png_decoder* d)
{
	uint8_t crc[4] = {};
	int status = 0;
	
	while (d->chunk_remaining > 0) {
		const uint32_t n = d->chunk_remaining < PNG_READ_BUFFER_SIZE ? d->chunk_remaining : PNG_READ_BUFFER_SIZE;
		status = png_chunk_read(d, d->buffer, n);
		
		if (status != PNG_SUCCESS) {
			return status;
		}
	}
	
	status = png_read_exact(d->file, crc, sizeof(crc));
	
	if (status != PNG_SUCCESS) {
		return status;
	}
	
	if (png_read_u32(crc) != (d->chunk_crc ^ 0xFFFFFFFFu)) {
		return PNG_CRC_MISMATCH;
	}
	
	return PNG_SUCCESS;
}

static int png_chunk_is(const png_decoder* d, const char* type)
{
	return memcmp(d->chunk_type, type, 4) == 0;
}

static int png_handle_ihdr(png_decoder* d)
{
	uint8_t data[13] = {};
	size_t pixel_bytes = 0;
	unsigned depth = 0, compression = 0, filter = 0;
	int status = 0;
	
	if (d->chunk_length != 13) {
		return PNG_INVALID_HEADER;
	}
	
	status = png_chunk_read(d, data, 13);
	
	if (status != PNG_SUCCESS) {
		return status;
	}
	
	status = png_chunk_end(d);
	
	if (status != PNG_SUCCESS) {
		return status;
	}
	
	d->width = png_read_u32(data);
	d->height = png_read_u32(data + 4);
	d->bit_depth = depth = data[8];
	d->color_type = data[9];
	compression = data[10];
	filter = data[11];
	d->interlace = data[12];
	
	if (d->width == 0 || d->height == 0 || d->width > PNG_MAX_DIMENSION || d->height > PNG_MAX_DIMENSION) {
		return PNG_INVALID_HEADER;
	}
	
	switch (d->color_type) {
		case (PNG_COLOR_GRAY): {
			if (depth != 1 && depth != 2 && depth != 4 && depth != 8 && depth != 16) {
				return PNG_INVALID_HEADER;
			}
			
			d->channels = 1;
		} break;
		
		case (PNG_COLOR_RGB): {
			if (depth != 8 && depth != 16) {
				return PNG_INVALID_HEADER;
			}
			
			d->channels = 3;
		} break;
		
		case (PNG_COLOR_PALETTE): {
			if (depth != 1 && depth != 2 && depth != 4 && depth != 8) {
				return PNG_INVALID_HEADER;
			}
			
			d->channels = 1;
		} break;
		
		case (PNG_COLOR_GRAY_ALPHA): {
			if (depth != 8 && depth != 16) {
				return PNG_INVALID_HEADER;
			}
			
			d->channels = 2;
		} break;
		
		case (PNG_COLOR_RGBA): {
			if (depth != 8 && depth != 16) {
				return PNG_INVALID_HEADER;
			}
			
			d->channels = 4;
		} break;
		
		default: return PNG_INVALID_HEADER;
	}
	
	if (compression != 0 || filter != 0 || d->interlace > 1) {
		return PNG_INVALID_HEADER;
	}
	
	return png_pixel_buffer_size(d->width, d->height, &pixel_bytes);
}

static int png_handle_plte(png_decoder* d)
{
	unsigned i = 0, count = 0;
	int status = 0;
	
	if (d->color_type == PNG_COLOR_GRAY || d->color_type == PNG_COLOR_GRAY_ALPHA) {
		return PNG_INVALID_PALETTE;
	}
	
	if (d->chunk_length == 0 || d->chunk_length > 768 || d->chunk_length % 3 != 0) {
		return PNG_INVALID_PALETTE;
	}
	
	count = d->chunk_length / 3;
	
	if (d->color_type == PNG_COLOR_PALETTE && count > (1u << d->bit_depth)) {
		return PNG_INVALID_PALETTE;
	}
	
	status = png_chunk_read(d, d->buffer, d->chunk_length);
	
	if (status != PNG_SUCCESS) {
		return status;
	}
	
	status = png_chunk_end(d);
	
	if (status != PNG_SUCCESS) {
		return status;
	}
	
	for (i = 0; i < count; i++) {
		const uint8_t* rgb = d->buffer + i * 3u;
		d->palette[i] = (uint32_t)rgb[0] | ((uint32_t)rgb[1] << 8) | ((uint32_t)rgb[2] << 16) | 0xFF000000u;
	}
	
	d->palette_count = count;
	return PNG_SUCCESS;
}

static int png_handle_trns(png_decoder* d)
{
	unsigned i = 0;
	int status = 0;
	
	switch (d->color_type) {
		case (PNG_COLOR_GRAY): {
			if (d->chunk_length != 2) {
				return PNG_INVALID_TRANSPARENCY;
			}
		} break;
		
		case (PNG_COLOR_RGB): {
			if (d->chunk_length != 6) {
				return PNG_INVALID_TRANSPARENCY;
			}
		} break;
		
		case (PNG_COLOR_PALETTE): {
			if (d->chunk_length > d->palette_count) {
				return PNG_INVALID_TRANSPARENCY;
			}
		} break;
		
		default: return PNG_INVALID_TRANSPARENCY;
	}
	
	status = png_chunk_read(d, d->buffer, d->chunk_length);
	
	if (status != PNG_SUCCESS) {
		return status;
	}
	
	status = png_chunk_end(d);
	
	if (status != PNG_SUCCESS) {
		return status;
	}
	
	if (d->color_type == PNG_COLOR_PALETTE) {
		for (i = 0; i < d->chunk_length; i++) {
			d->palette[i] = (d->palette[i] & 0x00FFFFFFu) | ((uint32_t)d->buffer[i] << 24);
		}
	}
	
	else {
		for (i = 0; i < d->chunk_length / 2; i++) {
			d->trns[i] = (uint16_t)(((unsigned)d->buffer[i * 2] << 8) | d->buffer[i * 2 + 1]);
		}
		
		d->has_trns = 1;
	}
	
	return PNG_SUCCESS;
}

static int png_decode_image_data(png_decoder* d, uint32_t** out_pixels)
{
	const unsigned bits_per_pixel = d->channels * d->bit_depth;
	const unsigned passes = d->interlace ? 7u : 1u;
	unsigned pass = 0;
	uint64_t total = 0;
	size_t pixel_bytes = 0;
	int status = 0;
	
	for (pass = 0; pass < passes; pass++) {
		uint32_t x0 = 0, y0 = 0, dx = 0, dy = 0, pw = 0, ph = 0;
		uint64_t row_bytes = 0, pass_bytes = 0;
		png_get_pass(d->interlace, pass, d->width, d->height, &x0, &y0, &dx, &dy, &pw, &ph);
		
		if (pw == 0 || ph == 0) {
			continue;
		}
		
		row_bytes = ((uint64_t)pw * bits_per_pixel + 7u) / 8u + 1u;
		
		if (!png_checked_mul(row_bytes, ph, &pass_bytes) || pass_bytes > UINT64_MAX - total) {
			return PNG_IMAGE_TOO_LARGE;
		}
		
		total += pass_bytes;
	}
	
	#if SIZE_MAX < UINT64_MAX
	if (total > (uint64_t)SIZE_MAX) {
		return PNG_IMAGE_TOO_LARGE;
	}
	#endif
	
	status = png_pixel_buffer_size(d->width, d->height, &pixel_bytes);
	
	if (status != PNG_SUCCESS) {
		return status;
	}
	
	d->out_size = (size_t)total;
	d->out_pos = 0;
	d->out = (uint8_t*)malloc(d->out_size);
	
	if (!d->out) {
		return PNG_OUT_OF_MEMORY;
	}
	
	*out_pixels = (uint32_t*)malloc(pixel_bytes);
	
	if (!*out_pixels) {
		return PNG_OUT_OF_MEMORY;
	}
	
	d->in = d->in_end = d->buffer;
	status = png_inflate(d);
	
	if (d->read_status != PNG_SUCCESS) {
		return d->read_status;
	}
	
	if (status != PNG_SUCCESS) {
		return status;
	}
	
	d->in = d->in_end;
	
	while (!d->idat_exhausted) {
		if (png_idat_refill(d)) {
			d->in = d->in_end;
		}
		
		else {
			d->idat_exhausted = 1;
		}
	}
	
	if (d->read_status != PNG_SUCCESS) {
		return d->read_status;
	}
	
	status = png_reconstruct(d, *out_pixels);
	free(d->out);
	d->out = nullptr;
	return status;
}

static int png_idat_refill(png_decoder* d)
{
	int status = 0;
	
	for (;;) {
		if (d->chunk_remaining > 0) {
			const uint32_t n = d->chunk_remaining < PNG_READ_BUFFER_SIZE ? d->chunk_remaining : PNG_READ_BUFFER_SIZE;
			status = png_chunk_read(d, d->buffer, n);
			
			if (status != PNG_SUCCESS) {
				d->read_status = status;
				return 0;
			}
			
			d->in = d->buffer;
			d->in_end = d->buffer + n;
			return 1;
		}
		
		status = png_chunk_end(d);
		
		if (status != PNG_SUCCESS) {
			d->read_status = status;
			return 0;
		}
		
		status = png_chunk_begin(d);
		
		if (status != PNG_SUCCESS) {
			d->read_status = status;
			return 0;
		}
		
		if (!png_chunk_is(d, "IDAT")) {
			d->have_pending_chunk = 1;
			return 0;
		}
	}
}

static void png_bits_refill(png_decoder* d)
{
	while (d->bit_count <= 56) {
		uint64_t byte = 0;
		
		if (d->in == d->in_end && !d->idat_exhausted && !png_idat_refill(d)) {
			d->idat_exhausted = 1;
		}
		
		if (d->in != d->in_end) {
			byte = *d->in++;
		}
		
		else {
			d->pad_bits += 8;
		}
		
		d->bit_buffer |= byte << d->bit_count;
		d->bit_count += 8;
	}
}

static uint32_t png_get_bits(png_decoder* d, const unsigned count)
{
	uint32_t value = 0;
	
	if (d->bit_count < count) {
		png_bits_refill(d);
	}
	
	value = (uint32_t)(d->bit_buffer & (((uint64_t)1 << count) - 1u));
	d->bit_buffer >>= count;
	d->bit_count -= count;
	return value;
}

static int png_bits_overrun(const png_decoder* d)
{
	return d->bit_count < d->pad_bits;
}

static int png_huffman_build(png_huffman* h, const uint8_t* lengths, const unsigned count, const int allow_incomplete)
{
	uint16_t offsets[PNG_HUFFMAN_MAX_BITS + 2] = {};
	unsigned len = 0, sym = 0, total = 0, code = 0, index = 0;
	int left = 1;
	memset(h->count, 0, sizeof(h->count));
	
	for (sym = 0; sym < count; sym++) {
		h->count[lengths[sym]]++;
	}
	
	h->count[0] = 0;
	
	for (len = 1; len <= PNG_HUFFMAN_MAX_BITS; len++) {
		left <<= 1;
		left -= h->count[len];
		
		if (left < 0) {
			return PNG_INVALID_DEFLATE_DATA;
		}
		
		total += h->count[len];
	}
	
	if (left > 0 && (!allow_incomplete || total > 1)) {
		return PNG_INVALID_DEFLATE_DATA;
	}
	
	offsets[1] = 0;
	
	for (len = 1; len <= PNG_HUFFMAN_MAX_BITS; len++) {
		offsets[len + 1] = (uint16_t)(offsets[len] + h->count[len]);
	}
	
	for (sym = 0; sym < count; sym++) {
		if (lengths[sym] != 0) {
			h->symbol[offsets[lengths[sym]]++] = (uint16_t)sym;
		}
	}
	
	memset(h->fast, 0, sizeof(h->fast));
	
	for (len = 1; len <= PNG_HUFFMAN_FAST_BITS; len++) {
		unsigned k = 0;
		
		for (k = 0; k < h->count[len]; k++) {
			const unsigned entry = (len << 9) | h->symbol[index++];
			const unsigned start = png_reverse_bits(code++, len);
			
			for (unsigned i = start; i < PNG_HUFFMAN_FAST_SIZE; i += 1u << len) {
				h->fast[i] = (uint16_t)entry;
			}
		}
		
		code <<= 1;
	}
	
	return PNG_SUCCESS;
}

static int png_huffman_decode(png_decoder* d, const png_huffman* h)
{
	unsigned entry = 0, len = 0;
	int code = 0, first = 0, index = 0;
	uint64_t bits = 0;
	
	if (d->bit_count < PNG_HUFFMAN_MAX_BITS) {
		png_bits_refill(d);
	}
	
	entry = h->fast[d->bit_buffer & (PNG_HUFFMAN_FAST_SIZE - 1u)];
	
	if (entry != 0) {
		len = entry >> 9;
		d->bit_buffer >>= len;
		d->bit_count -= len;
		return (int)(entry & 0x1FFu);
	}
	
	bits = d->bit_buffer;
	
	for (len = 1; len <= PNG_HUFFMAN_MAX_BITS; len++) {
		const int count = h->count[len];
		code |= (int)(bits & 1u);
		bits >>= 1;
		
		if (code - first < count) {
			d->bit_buffer >>= len;
			d->bit_count -= len;
			return h->symbol[index + (code - first)];
		}
		
		index += count;
		first = (first + count) << 1;
		code <<= 1;
	}
	
	return -1;
}

static int png_inflate(png_decoder* d)
{
	uint32_t cmf = 0, flg = 0, adler = 0, i = 0;
	unsigned final = 0, type = 0;
	int status = 0;
	cmf = png_get_bits(d, 8);
	flg = png_get_bits(d, 8);
	
	if (png_bits_overrun(d)) {
		return PNG_INVALID_DEFLATE_DATA;
	}
	
	if ((cmf & 0x0Fu) != 8 || (cmf >> 4) > 7 || ((cmf << 8) | flg) % 31u != 0 || (flg & 0x20u) != 0) {
		return PNG_INVALID_ZLIB_HEADER;
	}
	
	do {
		final = png_get_bits(d, 1);
		type = png_get_bits(d, 2);
		
		if (png_bits_overrun(d)) {
			return PNG_INVALID_DEFLATE_DATA;
		}
		
		switch (type) {
			case (0): {
				status = png_inflate_stored(d);
			} break;
			
			case (1): {
				status = png_inflate_fixed_tables(d);
				
				if (status == PNG_SUCCESS) {
					status = png_inflate_codes(d);
				}
			} break;
			
			case (2): {
				status = png_inflate_dynamic_tables(d);
				
				if (status == PNG_SUCCESS) {
					status = png_inflate_codes(d);
				}
			} break;
			
			default: {
				status = PNG_INVALID_DEFLATE_DATA;
			} break;
		}
		
		if (status != PNG_SUCCESS) {
			return status;
		}
	} while (!final);
	
	if (d->out_pos != d->out_size) {
		return PNG_IMAGE_DATA_SIZE_MISMATCH;
	}
	
	png_get_bits(d, d->bit_count & 7u);
	adler = 0;
	
	for (i = 0; i < 4; i++) {
		adler = (adler << 8) | png_get_bits(d, 8);
	}
	
	if (png_bits_overrun(d)) {
		return PNG_INVALID_DEFLATE_DATA;
	}
	
	if (adler != png_adler32(d->out, d->out_size)) {
		return PNG_ADLER32_MISMATCH;
	}
	
	return PNG_SUCCESS;
}

static int png_inflate_stored(png_decoder* d)
{
	uint32_t len = 0, nlen = 0;
	png_get_bits(d, d->bit_count & 7u);
	len = png_get_bits(d, 16);
	nlen = png_get_bits(d, 16);
	
	if (png_bits_overrun(d) || len != (~nlen & 0xFFFFu)) {
		return PNG_INVALID_DEFLATE_DATA;
	}
	
	if (len > d->out_size - d->out_pos) {
		return PNG_IMAGE_DATA_SIZE_MISMATCH;
	}
	
	while (len > 0 && d->bit_count > 0) {
		if (d->bit_count - 8u < d->pad_bits) {
			return PNG_INVALID_DEFLATE_DATA;
		}
		
		d->out[d->out_pos++] = (uint8_t)d->bit_buffer;
		d->bit_buffer >>= 8;
		d->bit_count -= 8;
		len--;
	}
	
	while (len > 0) {
		size_t n = 0;
		
		if (d->in == d->in_end) {
			if (d->idat_exhausted || !png_idat_refill(d)) {
				d->idat_exhausted = 1;
				return PNG_INVALID_DEFLATE_DATA;
			}
		}
		
		n = (size_t)(d->in_end - d->in);
		
		if (n > len) {
			n = len;
		}
		
		memcpy(d->out + d->out_pos, d->in, n);
		d->out_pos += n;
		d->in += n;
		len -= (uint32_t)n;
	}
	
	return PNG_SUCCESS;
}

static int png_inflate_fixed_tables(png_decoder* d)
{
	uint8_t lengths[PNG_HUFFMAN_MAX_SYMBOLS] = {};
	unsigned i = 0;
	int status = 0;
	
	for (i = 0; i < 144; i++) {
		lengths[i] = 8;
	}
	
	for (; i < 256; i++) {
		lengths[i] = 9;
	}
	
	for (; i < 280; i++) {
		lengths[i] = 7;
	}
	
	for (; i < 288; i++) {
		lengths[i] = 8;
	}
	
	status = png_huffman_build(&d->literal, lengths, 288, 0);
	
	if (status != PNG_SUCCESS) {
		return status;
	}
	
	for (i = 0; i < 32; i++) {
		lengths[i] = 5;
	}
	
	return png_huffman_build(&d->distance, lengths, 32, 0);
}

static int png_inflate_dynamic_tables(png_decoder* d)
{
	uint8_t lengths[PNG_LITLEN_CODES + PNG_DIST_CODES] = {};
	uint8_t codelen_lengths[PNG_CODELEN_CODES] = {};
	unsigned hlit = 0, hdist = 0, hclen = 0, total = 0, i = 0;
	int status = 0;
	hlit = png_get_bits(d, 5) + 257u;
	hdist = png_get_bits(d, 5) + 1u;
	hclen = png_get_bits(d, 4) + 4u;
	
	if (png_bits_overrun(d) || hlit > PNG_LITLEN_CODES || hdist > PNG_DIST_CODES) {
		return PNG_INVALID_DEFLATE_DATA;
	}
	
	for (i = 0; i < hclen; i++) {
		codelen_lengths[png_codelen_order[i]] = (uint8_t)png_get_bits(d, 3);
	}
	
	if (png_bits_overrun(d)) {
		return PNG_INVALID_DEFLATE_DATA;
	}
	
	status = png_huffman_build(&d->codelen, codelen_lengths, PNG_CODELEN_CODES, 0);
	
	if (status != PNG_SUCCESS) {
		return status;
	}
	
	total = hlit + hdist;
	i = 0;
	
	while (i < total) {
		const int sym = png_huffman_decode(d, &d->codelen);
		
		if (sym < 0 || png_bits_overrun(d)) {
			return PNG_INVALID_DEFLATE_DATA;
		}
		
		if (sym < 16) {
			lengths[i++] = (uint8_t)sym;
		}
		
		else {
			unsigned repeat = 0;
			uint8_t value = 0;
			
			if (sym == 16) {
				if (i == 0) {
					return PNG_INVALID_DEFLATE_DATA;
				}
				
				value = lengths[i - 1];
				repeat = 3u + png_get_bits(d, 2);
			}
			
			else if (sym == 17) {
				repeat = 3u + png_get_bits(d, 3);
			}
			
			else {
				repeat = 11u + png_get_bits(d, 7);
			}
			
			if (png_bits_overrun(d) || repeat > total - i) {
				return PNG_INVALID_DEFLATE_DATA;
			}
			
			while (repeat-- > 0) {
				lengths[i++] = value;
			}
		}
	}
	
	if (lengths[256] == 0) {
		return PNG_INVALID_DEFLATE_DATA;
	}
	
	status = png_huffman_build(&d->literal, lengths, hlit, 1);
	
	if (status != PNG_SUCCESS) {
		return status;
	}
	
	return png_huffman_build(&d->distance, lengths + hlit, hdist, 1);
}

static int png_inflate_codes(png_decoder* d)
{
	for (;;) {
		int sym = png_huffman_decode(d, &d->literal);
		
		if (sym < 0 || png_bits_overrun(d)) {
			return PNG_INVALID_DEFLATE_DATA;
		}
		
		if (sym < 256) {
			if (d->out_pos >= d->out_size) {
				return PNG_IMAGE_DATA_SIZE_MISMATCH;
			}
			
			d->out[d->out_pos++] = (uint8_t)sym;
		}
		
		else if (sym == 256) {
			return PNG_SUCCESS;
		}
		
		else {
			unsigned length = 0, dist = 0;
			int dsym = 0;
			uint8_t* dst = nullptr;
			const uint8_t* src = nullptr;
			sym -= 257;
			
			if (sym >= 29) {
				return PNG_INVALID_DEFLATE_DATA;
			}
			
			length = png_length_base[sym] + png_get_bits(d, png_length_extra[sym]);
			dsym = png_huffman_decode(d, &d->distance);
			
			if (dsym < 0 || dsym >= 30) {
				return PNG_INVALID_DEFLATE_DATA;
			}
			
			dist = png_dist_base[dsym] + png_get_bits(d, png_dist_extra[dsym]);
			
			if (png_bits_overrun(d)) {
				return PNG_INVALID_DEFLATE_DATA;
			}
			
			if (dist > d->out_pos) {
				return PNG_INVALID_DEFLATE_DATA;
			}
			
			if (length > d->out_size - d->out_pos) {
				return PNG_IMAGE_DATA_SIZE_MISMATCH;
			}
			
			dst = d->out + d->out_pos;
			src = dst - dist;
			
			if (dist >= length) {
				memcpy(dst, src, length);
			}
			
			else {
				unsigned k = 0;
				
				for (k = 0; k < length; k++) {
					dst[k] = src[k];
				}
			}
			
			d->out_pos += length;
		}
	}
}

static int png_reconstruct(const png_decoder* d, uint32_t* pixels)
{
	const unsigned bits_per_pixel = d->channels * d->bit_depth;
	const size_t filter_bpp = (bits_per_pixel + 7u) / 8u;
	const unsigned passes = d->interlace ? 7u : 1u;
	unsigned pass = 0;
	size_t offset = 0;
	int status = 0;
	
	for (pass = 0; pass < passes; pass++) {
		uint32_t x0 = 0, y0 = 0, dx = 0, dy = 0, pw = 0, ph = 0, y = 0;
		size_t row_bytes = 0;
		const uint8_t* prev = nullptr;
		png_get_pass(d->interlace, pass, d->width, d->height, &x0, &y0, &dx, &dy, &pw, &ph);
		
		if (pw == 0 || ph == 0) {
			continue;
		}
		
		row_bytes = (size_t)(((uint64_t)pw * bits_per_pixel + 7u) / 8u);
		
		for (y = 0; y < ph; y++) {
			uint8_t* row = d->out + offset + 1;
			const size_t out_y = (size_t)y0 + (size_t)y * dy;
			status = png_unfilter_row(row, prev, row_bytes, filter_bpp, d->out[offset]);
			
			if (status != PNG_SUCCESS) {
				return status;
			}
			
			status = png_convert_row(d, row, pw, pixels + out_y * d->width + x0, dx);
			
			if (status != PNG_SUCCESS) {
				return status;
			}
			
			prev = row;
			offset += row_bytes + 1u;
		}
	}
	
	return PNG_SUCCESS;
}

static int png_unfilter_row(uint8_t* row, const uint8_t* prev, const size_t size, const size_t bpp, const unsigned filter)
{
	size_t i = 0;
	
	switch (filter) {
		case (0): {
		} break;
		
		case (1): {
			for (i = bpp; i < size; i++) {
				row[i] = (uint8_t)(row[i] + row[i - bpp]);
			}
		} break;
		
		case (2): {
			if (prev) {
				for (i = 0; i < size; i++) {
					row[i] = (uint8_t)(row[i] + prev[i]);
				}
			}
		} break;
		
		case (3): {
			if (prev) {
				for (i = 0; i < bpp && i < size; i++) {
					row[i] = (uint8_t)(row[i] + (prev[i] >> 1));
				}
				
				for (; i < size; i++) {
					row[i] = (uint8_t)(row[i] + ((row[i - bpp] + prev[i]) >> 1));
				}
			}
			
			else {
				for (i = bpp; i < size; i++) {
					row[i] = (uint8_t)(row[i] + (row[i - bpp] >> 1));
				}
			}
		} break;
		
		case (4): {
			if (prev) {
				for (i = 0; i < bpp && i < size; i++) {
					row[i] = (uint8_t)(row[i] + prev[i]);
				}
				
				for (; i < size; i++) {
					row[i] = (uint8_t)(row[i] + png_paeth(row[i - bpp], prev[i], prev[i - bpp]));
				}
			}
			
			else {
				for (i = bpp; i < size; i++) {
					row[i] = (uint8_t)(row[i] + row[i - bpp]);
				}
			}
		} break;
		
		default: return PNG_INVALID_FILTER_TYPE;
	}
	
	return PNG_SUCCESS;
}

#define PNG_PACK(r, g, b, a) ((uint32_t)(r) | ((uint32_t)(g) << 8) | ((uint32_t)(b) << 16) | ((uint32_t)(a) << 24))
#define PNG_U16(p) ((unsigned)(((unsigned)(p)[0] << 8) | (p)[1]))
#define PNG_SCALE16(v) (((v) + 128u) / 257u)

static int png_convert_row(const png_decoder* d, const uint8_t* row, const uint32_t count, uint32_t* dst, const uint32_t step)
{
	const unsigned depth = d->bit_depth;
	uint32_t x = 0;
	
	if (depth < 8) {
		const unsigned per_byte = 8u / depth;
		const unsigned mask = (1u << depth) - 1u;
		const unsigned scale = 255u / mask;
		
		for (x = 0; x < count; x++, dst += step) {
			const unsigned shift = 8u - depth * (x % per_byte + 1u);
			const unsigned v = ((unsigned)row[x / per_byte] >> shift) & mask;
			
			if (d->color_type == PNG_COLOR_PALETTE) {
				if (v >= d->palette_count) {
					return PNG_PALETTE_INDEX_OUT_OF_RANGE;
				}
				
				*dst = d->palette[v];
			}
			
			else {
				const unsigned g = v * scale;
				*dst = PNG_PACK(g, g, g, (d->has_trns && v == d->trns[0]) ? 0u : 255u);
			}
		}
		
		return PNG_SUCCESS;
	}
	
	switch (d->color_type) {
		case (PNG_COLOR_GRAY): {
			for (x = 0; x < count; x++, dst += step) {
				unsigned v = 0, g = 0;
				
				if (depth == 8) {
					v = row[x];
					g = v;
				}
				
				else {
					v = PNG_U16(row + (size_t)x * 2u);
					g = PNG_SCALE16(v);
				}
				
				*dst = PNG_PACK(g, g, g, (d->has_trns && v == d->trns[0]) ? 0u : 255u);
			}
		} break;
		
		case (PNG_COLOR_RGB): {
			for (x = 0; x < count; x++, dst += step) {
				unsigned r = 0, g = 0, b = 0, a = 255;
				
				if (depth == 8) {
					const uint8_t* p = row + (size_t)x * 3u;
					r = p[0]; g = p[1]; b = p[2];
					
					if (d->has_trns && r == d->trns[0] && g == d->trns[1] && b == d->trns[2]) {
						a = 0;
					}
				}
				
				else {
					const uint8_t* p = row + (size_t)x * 6u;
					r = PNG_U16(p); g = PNG_U16(p + 2); b = PNG_U16(p + 4);
					
					if (d->has_trns && r == d->trns[0] && g == d->trns[1] && b == d->trns[2]) {
						a = 0;
					}
					
					r = PNG_SCALE16(r); g = PNG_SCALE16(g); b = PNG_SCALE16(b);
				}
				
				*dst = PNG_PACK(r, g, b, a);
			}
		} break;
		
		case (PNG_COLOR_PALETTE): {
			for (x = 0; x < count; x++, dst += step) {
				if (row[x] >= d->palette_count) {
					return PNG_PALETTE_INDEX_OUT_OF_RANGE;
				}
				
				*dst = d->palette[row[x]];
			}
		} break;
		
		case (PNG_COLOR_GRAY_ALPHA): {
			for (x = 0; x < count; x++, dst += step) {
				unsigned g = 0, a = 0;
				
				if (depth == 8) {
					const uint8_t* p = row + (size_t)x * 2u;
					g = p[0]; a = p[1];
				}
				
				else {
					const uint8_t* p = row + (size_t)x * 4u;
					g = PNG_SCALE16(PNG_U16(p)); a = PNG_SCALE16(PNG_U16(p + 2));
				}
				
				*dst = PNG_PACK(g, g, g, a);
			}
		} break;
		
		default: {
			for (x = 0; x < count; x++, dst += step) {
				unsigned r = 0, g = 0, b = 0, a = 0;
				
				if (depth == 8) {
					const uint8_t* p = row + (size_t)x * 4u;
					r = p[0]; g = p[1]; b = p[2]; a = p[3];
				}
				
				else {
					const uint8_t* p = row + (size_t)x * 8u;
					r = PNG_SCALE16(PNG_U16(p)); g = PNG_SCALE16(PNG_U16(p + 2));
					b = PNG_SCALE16(PNG_U16(p + 4)); a = PNG_SCALE16(PNG_U16(p + 6));
				}
				
				*dst = PNG_PACK(r, g, b, a);
			}
		} break;
	}
	
	return PNG_SUCCESS;
}

static int png_filter_image(const uint32_t* pixels, const uint32_t width, const uint32_t height, uint8_t* filtered)
{
	const size_t row_bytes = (size_t)width * 4u;
	uint8_t* cur = (uint8_t*)malloc(row_bytes);
	uint8_t* prev = (uint8_t*)calloc(row_bytes, 1);
	uint32_t y = 0;
	
	if (!cur || !prev) {
		free(cur);
		free(prev);
		return PNG_OUT_OF_MEMORY;
	}
	
	for (y = 0; y < height; y++) {
		const uint32_t* src = pixels + (size_t)y * width;
		uint8_t* out = filtered + (size_t)y * (row_bytes + 1u);
		uint64_t best_cost = UINT64_MAX;
		unsigned filter = 0, best = 0;
		size_t i = 0;
		uint8_t* swap = nullptr;
		
		for (i = 0; i < width; i++) {
			const uint32_t p = src[i];
			cur[i * 4u + 0] = (uint8_t)p;
			cur[i * 4u + 1] = (uint8_t)(p >> 8);
			cur[i * 4u + 2] = (uint8_t)(p >> 16);
			cur[i * 4u + 3] = (uint8_t)(p >> 24);
		}
		
		for (filter = 0; filter < 5; filter++) {
			uint64_t cost = 0;
			
			for (i = 0; i < row_bytes && cost < best_cost; i++) {
				const int a = i >= 4 ? cur[i - 4] : 0;
				const int b = prev[i];
				const int c = i >= 4 ? prev[i - 4] : 0;
				int predict = 0;
				unsigned v = 0;
				
				switch (filter) {
					case (1): { predict = a;                  } break;
					case (2): { predict = b;                  } break;
					case (3): { predict = (a + b) >> 1;       } break;
					case (4): { predict = png_paeth(a, b, c); } break;
					default: break;
				}
				
				v = (uint8_t)(cur[i] - predict);
				cost += v < 128u ? v : 256u - v;
			}
			
			if (cost < best_cost) {
				best_cost = cost;
				best = filter;
			}
		}
		
		out[0] = (uint8_t)best;
		
		for (i = 0; i < row_bytes; i++) {
			const int a = i >= 4 ? cur[i - 4] : 0;
			const int b = prev[i];
			const int c = i >= 4 ? prev[i - 4] : 0;
			int predict = 0;
			
			switch (best) {
				case (1): { predict = a;                  } break;
				case (2): { predict = b;                  } break;
				case (3): { predict = (a + b) >> 1;       } break;
				case (4): { predict = png_paeth(a, b, c); } break;
				default: break;
			}
			
			out[i + 1] = (uint8_t)(cur[i] - predict);
		}
		
		swap = prev;
		prev = cur;
		cur = swap;
	}
	
	free(cur);
	free(prev);
	return PNG_SUCCESS;
}

static int png_deflate(const uint8_t* input, const size_t size, png_writer* out)
{
	constexpr uint8_t header[2] = { 0x78, 0x9C };
	png_deflater* z = nullptr;
	size_t pos = 0, inserted = 0, cur_dist = 0;
	unsigned cur_len = 0, c = 0, i = 0;
	int have_match = 0;
	int status = 0;
	uint8_t trailer[4] = {};
	memset(out, 0, sizeof(*out));
	z = (png_deflater*)calloc(1, sizeof(*z));
	
	if (!z) {
		return PNG_OUT_OF_MEMORY;
	}
	
	z->input = input;
	z->input_size = size;
	z->head = (size_t*)calloc(PNG_HASH_SIZE, sizeof(size_t));
	z->prev = (size_t*)calloc(PNG_WINDOW_SIZE, sizeof(size_t));
	z->sym_litlen = (uint16_t*)malloc(PNG_BLOCK_SYMBOLS * sizeof(uint16_t));
	z->sym_dist = (uint16_t*)malloc(PNG_BLOCK_SYMBOLS * sizeof(uint16_t));
	
	if (!z->head || !z->prev || !z->sym_litlen || !z->sym_dist ||
		!png_writer_reserve(&z->out, size / 4u < 65536u ? 65536u : size / 4u)) {
		status = PNG_OUT_OF_MEMORY;
		goto done;
	}
	
	for (c = 0; c < 29; c++) {
		unsigned l = 0;
		
		for (l = png_length_base[c]; l < png_length_base[c] + (1u << png_length_extra[c]) && l <= PNG_MAX_MATCH; l++) {
			z->length_code[l] = (uint8_t)c;
		}
	}
	
	for (i = 0; i < 288; i++) {
		z->fixed_lit_len[i] = (uint8_t)(i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8);
	}
	
	for (i = 0; i < 32; i++) {
		z->fixed_dist_len[i] = 5;
	}
	
	png_build_codes(z->fixed_lit_len, 288, z->fixed_lit_code);
	png_build_codes(z->fixed_dist_len, 32, z->fixed_dist_code);
	png_writer_bytes(&z->out, header, sizeof(header));
	
	while (pos < size) {
		if (!have_match) {
			for (; inserted <= pos; inserted++) {
				if (inserted + PNG_MIN_MATCH <= size) {
					png_deflate_insert(z, inserted);
				}
			}
			
			cur_len = png_deflate_find(z, pos, &cur_dist);
		}
		
		have_match = 0;
		
		if (cur_len >= PNG_MIN_MATCH && cur_len < PNG_LAZY_LIMIT && pos + 1 < size) {
			size_t next_dist = 0;
			unsigned next_len = 0;
			
			for (; inserted <= pos + 1; inserted++) {
				if (inserted + PNG_MIN_MATCH <= size) {
					png_deflate_insert(z, inserted);
				}
			}
			
			next_len = png_deflate_find(z, pos + 1, &next_dist);
			
			if (next_len > cur_len) {
				z->sym_litlen[z->sym_count] = input[pos];
				z->sym_dist[z->sym_count] = 0;
				z->sym_count++;
				pos++;
				cur_len = next_len;
				cur_dist = next_dist;
				have_match = 1;
				
				if (z->sym_count == PNG_BLOCK_SYMBOLS) {
					png_deflate_flush_block(z, pos, 0);
				}
				
				continue;
			}
		}
		
		if (cur_len >= PNG_MIN_MATCH) {
			z->sym_litlen[z->sym_count] = (uint16_t)cur_len;
			z->sym_dist[z->sym_count] = (uint16_t)cur_dist;
			z->sym_count++;
			
			for (; inserted < pos + cur_len; inserted++) {
				if (inserted + PNG_MIN_MATCH <= size) {
					png_deflate_insert(z, inserted);
				}
			}
			
			pos += cur_len;
		}
		
		else {
			z->sym_litlen[z->sym_count] = input[pos];
			z->sym_dist[z->sym_count] = 0;
			z->sym_count++;
			pos++;
		}
		
		if (z->sym_count == PNG_BLOCK_SYMBOLS) {
			png_deflate_flush_block(z, pos, 0);
		}
	}
	
	png_deflate_flush_block(z, size, 1);
	png_writer_align(&z->out);
	png_write_u32(trailer, png_adler32(input, size));
	png_writer_bytes(&z->out, trailer, sizeof(trailer));
	status = z->out.status;
	
done:
	if (status == PNG_SUCCESS) {
		*out = z->out;
	}
	
	else {
		free(z->out.data);
	}
	
	free(z->head);
	free(z->prev);
	free(z->sym_litlen);
	free(z->sym_dist);
	free(z);
	return status;
}

static void png_deflate_insert(const png_deflater* z, const size_t pos)
{
	const uint8_t* p = z->input + pos;
	const uint32_t key = (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16);
	const uint32_t hash = (uint32_t)(key * 2654435761u) >> (32u - PNG_HASH_BITS);
	z->prev[pos & PNG_WINDOW_MASK] = z->head[hash];
	z->head[hash] = pos + 1u;
}

static unsigned png_deflate_find(const png_deflater* z, const size_t pos, size_t* out_dist)
{
	const size_t avail = z->input_size - pos;
	const unsigned max_len = avail < PNG_MAX_MATCH ? (unsigned)avail : PNG_MAX_MATCH;
	unsigned best_len = PNG_MIN_MATCH - 1u, chain = PNG_MAX_CHAIN;
	size_t best_dist = 0, entry = 0;
	const uint8_t* cur = z->input + pos;
	
	if (max_len < PNG_MIN_MATCH) {
		return 0;
	}
	
	entry = z->prev[pos & PNG_WINDOW_MASK];
	
	while (entry != 0 && chain-- > 0) {
		const size_t cand = entry - 1u;
		const uint8_t* m = nullptr;
		size_t next = 0;
		
		if (cand >= pos || pos - cand > PNG_WINDOW_SIZE) {
			break;
		}
		
		m = z->input + cand;
		
		if (m[best_len] == cur[best_len] && m[0] == cur[0] && m[1] == cur[1]) {
			unsigned len = 2;
			
			while (len < max_len && m[len] == cur[len]) {
				len++;
			}
			
			if (len > best_len) {
				best_len = len;
				best_dist = pos - cand;
				
				if (len >= PNG_NICE_MATCH || len >= max_len) {
					break;
				}
			}
		}
		
		next = z->prev[cand & PNG_WINDOW_MASK];
		
		if (next == 0 || next - 1u >= cand) {
			break;
		}
		
		entry = next;
	}
	
	if (best_len < PNG_MIN_MATCH || (best_len == PNG_MIN_MATCH && best_dist > PNG_TOO_FAR)) {
		return 0;
	}
	
	*out_dist = best_dist;
	return best_len;
}

static void png_deflate_flush_block(png_deflater* z, const size_t end, const int final)
{
	uint32_t lit_freq[PNG_LITLEN_CODES] = {}, dist_freq[PNG_DIST_CODES] = {}, codelen_freq[PNG_CODELEN_CODES] = {};
	uint8_t lit_len[PNG_LITLEN_CODES] = {}, dist_len[PNG_DIST_CODES] = {}, codelen_len[PNG_CODELEN_CODES] = {};
	uint16_t lit_code[PNG_LITLEN_CODES] = {}, dist_code[PNG_DIST_CODES] = {}, codelen_code[PNG_CODELEN_CODES] = {};
	uint8_t all_lengths[PNG_LITLEN_CODES + PNG_DIST_CODES] = {};
	uint8_t rle_syms[PNG_LITLEN_CODES + PNG_DIST_CODES] = {}, rle_extras[PNG_LITLEN_CODES + PNG_DIST_CODES] = {};
	unsigned hlit = 0, hdist = 0, hclen = 0, rle_count = 0, i = 0;
	uint64_t dynamic_cost = 0, fixed_cost = 0, stored_cost = 0, pieces = 0;
	const size_t raw_size = end - z->block_start;
	
	for (size_t k = 0; k < z->sym_count; k++) {
		if (z->sym_dist[k] == 0) {
			lit_freq[z->sym_litlen[k]]++;
		}
		
		else {
			lit_freq[257u + z->length_code[z->sym_litlen[k]]]++;
			dist_freq[png_dist_code(z->sym_dist[k])]++;
		}
	}
	
	lit_freq[256] = 1;
	png_build_lengths(lit_freq, PNG_LITLEN_CODES, 15, lit_len);
	png_build_lengths(dist_freq, PNG_DIST_CODES, 15, dist_len);
	png_build_codes(lit_len, PNG_LITLEN_CODES, lit_code);
	png_build_codes(dist_len, PNG_DIST_CODES, dist_code);
	hlit = PNG_LITLEN_CODES;
	
	while (hlit > 257 && lit_len[hlit - 1] == 0) {
		hlit--;
	}
	
	hdist = PNG_DIST_CODES;
	
	while (hdist > 1 && dist_len[hdist - 1] == 0) {
		hdist--;
	}
	
	memcpy(all_lengths, lit_len, hlit);
	memcpy(all_lengths + hlit, dist_len, hdist);
	rle_count = png_rle_lengths(all_lengths, hlit + hdist, rle_syms, rle_extras);
	
	for (i = 0; i < rle_count; i++) {
		codelen_freq[rle_syms[i]]++;
	}
	
	png_build_lengths(codelen_freq, PNG_CODELEN_CODES, 7, codelen_len);
	png_build_codes(codelen_len, PNG_CODELEN_CODES, codelen_code);
	hclen = PNG_CODELEN_CODES;
	
	while (hclen > 4 && codelen_len[png_codelen_order[hclen - 1]] == 0) {
		hclen--;
	}
	
	dynamic_cost = 3u + 5u + 5u + 4u + 3u * (uint64_t)hclen;
	
	for (i = 0; i < rle_count; i++) {
		dynamic_cost += codelen_len[rle_syms[i]];
		dynamic_cost += rle_syms[i] == 16 ? 2u : rle_syms[i] == 17 ? 3u : rle_syms[i] == 18 ? 7u : 0u;
	}
	
	fixed_cost = 3u;
	
	for (i = 0; i < PNG_LITLEN_CODES; i++) {
		const uint64_t extra = i >= 257 ? png_length_extra[i - 257] : 0u;
		dynamic_cost += (uint64_t)lit_freq[i] * (lit_len[i] + extra);
		fixed_cost += (uint64_t)lit_freq[i] * (z->fixed_lit_len[i] + extra);
	}
	
	for (i = 0; i < PNG_DIST_CODES; i++) {
		dynamic_cost += (uint64_t)dist_freq[i] * (dist_len[i] + (uint64_t)png_dist_extra[i]);
		fixed_cost += (uint64_t)dist_freq[i] * (5u + (uint64_t)png_dist_extra[i]);
	}
	
	pieces = raw_size == 0 ? 1u : ((uint64_t)raw_size + 65534u) / 65535u;
	stored_cost = pieces * (3u + 7u + 32u) + (uint64_t)raw_size * 8u;
	
	if (stored_cost < dynamic_cost && stored_cost < fixed_cost) {
		const uint8_t* src = z->input + z->block_start;
		size_t remaining = raw_size;
		
		do {
			const size_t n = remaining < 65535u ? remaining : 65535u;
			const uint32_t len = (uint32_t)n;
			remaining -= n;
			png_put_bits(&z->out, (final && remaining == 0) ? 1u : 0u, 1);
			png_put_bits(&z->out, 0, 2);
			png_writer_align(&z->out);
			png_put_bits(&z->out, len, 16);
			png_put_bits(&z->out, ~len & 0xFFFFu, 16);
			png_writer_bytes(&z->out, src, n);
			src += n;
		} while (remaining > 0);
	}
	
	else if (fixed_cost <= dynamic_cost) {
		png_put_bits(&z->out, final ? 1u : 0u, 1);
		png_put_bits(&z->out, 1, 2);
		png_deflate_write_symbols(z, z->fixed_lit_code, z->fixed_lit_len, z->fixed_dist_code, z->fixed_dist_len);
	}
	
	else {
		png_put_bits(&z->out, final ? 1u : 0u, 1);
		png_put_bits(&z->out, 2, 2);
		png_put_bits(&z->out, hlit - 257u, 5);
		png_put_bits(&z->out, hdist - 1u, 5);
		png_put_bits(&z->out, hclen - 4u, 4);
		
		for (i = 0; i < hclen; i++) {
			png_put_bits(&z->out, codelen_len[png_codelen_order[i]], 3);
		}
		
		for (i = 0; i < rle_count; i++) {
			const unsigned sym = rle_syms[i];
			png_put_bits(&z->out, codelen_code[sym], codelen_len[sym]);
			
			if (sym == 16) {
				png_put_bits(&z->out, rle_extras[i], 2);
			}
			
			else if (sym == 17) {
				png_put_bits(&z->out, rle_extras[i], 3);
			}
			
			else if (sym == 18) {
				png_put_bits(&z->out, rle_extras[i], 7);
			}
		}
		
		png_deflate_write_symbols(z, lit_code, lit_len, dist_code, dist_len);
	}
	
	z->sym_count = 0;
	z->block_start = end;
}

static void png_deflate_write_symbols(png_deflater* z, const uint16_t* lit_code, const uint8_t* lit_len, const uint16_t* dist_code, const uint8_t* dist_len)
{
	for (size_t k = 0; k < z->sym_count; k++) {
		const unsigned litlen = z->sym_litlen[k];
		const unsigned dist = z->sym_dist[k];
		
		if (dist == 0) {
			png_put_bits(&z->out, lit_code[litlen], lit_len[litlen]);
		}
		
		else {
			const unsigned lc = z->length_code[litlen];
			const unsigned dc = png_dist_code(dist);
			png_put_bits(&z->out, lit_code[257u + lc], lit_len[257u + lc]);
			png_put_bits(&z->out, litlen - png_length_base[lc], png_length_extra[lc]);
			png_put_bits(&z->out, dist_code[dc], dist_len[dc]);
			png_put_bits(&z->out, dist - png_dist_base[dc], png_dist_extra[dc]);
		}
	}
	
	png_put_bits(&z->out, lit_code[256], lit_len[256]);
}

static unsigned png_dist_code(const unsigned dist)
{
	unsigned v = 0, top = 0;
	
	if (dist <= 4) {
		return dist - 1u;
	}
	
	v = dist - 1u;
	
	while ((v >> (top + 1u)) != 0) {
		top++;
	}
	
	return 2u * top + ((v >> (top - 1u)) & 1u);
}

static void png_build_lengths(const uint32_t* freq, const unsigned count, const unsigned limit, uint8_t* lengths)
{
	uint32_t weights[PNG_HUFFMAN_MAX_SYMBOLS] = {};
	uint16_t symbols[PNG_HUFFMAN_MAX_SYMBOLS] = {};
	unsigned bl_count[PNG_HUFFMAN_MAX_BITS + 1] = {};
	unsigned n = 0, i = 0, j = 0, len = 0;
	uint32_t kraft = 0;
	memset(lengths, 0, count);
	
	for (i = 0; i < count; i++) {
		if (freq[i] != 0) {
			weights[n] = freq[i];
			symbols[n] = (uint16_t)i;
			n++;
		}
	}
	
	for (i = 0; n < 2; i++) {
		if (freq[i] == 0) {
			weights[n] = 1;
			symbols[n] = (uint16_t)i;
			n++;
		}
	}
	
	for (i = 1; i < n; i++) {
		const uint32_t w = weights[i];
		const uint16_t s = symbols[i];
		j = i;
		
		while (j > 0 && (weights[j - 1] > w || (weights[j - 1] == w && symbols[j - 1] > s))) {
			weights[j] = weights[j - 1];
			symbols[j] = symbols[j - 1];
			j--;
		}
		
		weights[j] = w;
		symbols[j] = s;
	}
	
	png_minimum_redundancy(weights, (int)n);
	
	for (i = 0; i < n; i++) {
		bl_count[weights[i] > limit ? limit : weights[i]]++;
	}
	
	kraft = 0;
	
	for (len = 1; len <= limit; len++) {
		kraft += (uint32_t)bl_count[len] << (limit - len);
	}
	
	while (kraft > (1u << limit)) {
		bl_count[limit]--;
		
		for (len = limit - 1u; len > 0; len--) {
			if (bl_count[len] != 0) {
				bl_count[len]--;
				bl_count[len + 1u] += 2u;
				break;
			}
		}
		
		kraft--;
	}
	
	j = 0;
	
	for (len = limit; len > 0; len--) {
		for (i = 0; i < bl_count[len]; i++) {
			lengths[symbols[j++]] = (uint8_t)len;
		}
	}
}

static void png_minimum_redundancy(uint32_t* a, const int n)
{
	int root = 0, leaf = 0, next = 0, avbl = 0, used = 0, depth = 0;
	a[0] += a[1];
	root = 0;
	leaf = 2;
	
	for (next = 1; next < n - 1; next++) {
		if (leaf >= n || a[root] < a[leaf]) {
			a[next] = a[root];
			a[root++] = (uint32_t)next;
		}
		
		else {
			a[next] = a[leaf++];
		}
		
		if (leaf >= n || (root < next && a[root] < a[leaf])) {
			a[next] += a[root];
			a[root++] = (uint32_t)next;
		}
		
		else {
			a[next] += a[leaf++];
		}
	}
	
	a[n - 2] = 0;
	
	for (next = n - 3; next >= 0; next--) {
		a[next] = a[a[next]] + 1u;
	}
	
	avbl = 1;
	used = depth = 0;
	root = n - 2;
	next = n - 1;
	
	while (avbl > 0) {
		while (root >= 0 && (int)a[root] == depth) {
			used++;
			root--;
		}
		
		while (avbl > used) {
			a[next--] = (uint32_t)depth;
			avbl--;
		}
		
		avbl = 2 * used;
		depth++;
		used = 0;
	}
}

static void png_build_codes(const uint8_t* lengths, const unsigned count, uint16_t* codes)
{
	unsigned bl_count[PNG_HUFFMAN_MAX_BITS + 1] = {}, next_code[PNG_HUFFMAN_MAX_BITS + 1] = {};
	unsigned i = 0, code = 0;
	
	for (i = 0; i < count; i++) {
		bl_count[lengths[i]]++;
	}
	
	bl_count[0] = 0;
	next_code[0] = 0;
	
	for (i = 1; i <= PNG_HUFFMAN_MAX_BITS; i++) {
		code = (code + bl_count[i - 1]) << 1;
		next_code[i] = code;
	}
	
	for (i = 0; i < count; i++) {
		codes[i] = lengths[i] ? (uint16_t)png_reverse_bits(next_code[lengths[i]]++, lengths[i]) : 0;
	}
}

static unsigned png_rle_lengths(const uint8_t* lengths, const unsigned count, uint8_t* syms, uint8_t* extras)
{
	unsigned out = 0, i = 0;
	
	while (i < count) {
		const uint8_t value = lengths[i];
		unsigned run = 1;
		
		while (i + run < count && lengths[i + run] == value) {
			run++;
		}
		
		i += run;
		
		if (value == 0) {
			while (run >= 11) {
				const unsigned r = run < 138 ? run : 138;
				syms[out] = 18; extras[out++] = (uint8_t)(r - 11u);
				run -= r;
			}
			
			if (run >= 3) {
				syms[out] = 17; extras[out++] = (uint8_t)(run - 3u);
				run = 0;
			}
		}
		
		else {
			syms[out] = value; extras[out++] = 0;
			run--;
			
			while (run >= 3) {
				const unsigned r = run < 6 ? run : 6;
				syms[out] = 16; extras[out++] = (uint8_t)(r - 3u);
				run -= r;
			}
		}
		
		while (run > 0) {
			syms[out] = value; extras[out++] = 0;
			run--;
		}
	}
	
	return out;
}

static int png_writer_reserve(png_writer* w, const size_t extra)
{
	size_t needed = 0, capacity = 0;
	uint8_t* data = nullptr;
	
	if (w->status != PNG_SUCCESS) {
		return 0;
	}
	
	if (extra <= w->capacity - w->size) {
		return 1;
	}
	
	if (extra > SIZE_MAX - w->size) {
		w->status = PNG_OUT_OF_MEMORY;
		return 0;
	}
	
	needed = w->size + extra;
	capacity = w->capacity + w->capacity / 2u;
	
	if (capacity < w->capacity || capacity < needed) {
		capacity = needed;
	}
	
	data = (uint8_t*)realloc(w->data, capacity);
	
	if (!data) {
		w->status = PNG_OUT_OF_MEMORY;
		return 0;
	}
	
	w->data = data;
	w->capacity = capacity;
	return 1;
}

static void png_writer_bytes(png_writer* w, const uint8_t* data, const size_t size)
{
	if (size == 0 || !png_writer_reserve(w, size)) {
		return;
	}
	
	memcpy(w->data + w->size, data, size);
	w->size += size;
}

static void png_put_bits(png_writer* w, const uint32_t value, const unsigned count)
{
	w->bit_buffer |= (uint64_t)value << w->bit_count;
	w->bit_count += count;
	
	if (w->bit_count >= 32) {
		uint8_t bytes[4] = {};
		bytes[0] = (uint8_t)w->bit_buffer;
		bytes[1] = (uint8_t)(w->bit_buffer >> 8);
		bytes[2] = (uint8_t)(w->bit_buffer >> 16);
		bytes[3] = (uint8_t)(w->bit_buffer >> 24);
		png_writer_bytes(w, bytes, 4);
		w->bit_buffer >>= 32;
		w->bit_count -= 32;
	}
}

static void png_writer_align(png_writer* w)
{
	while (w->bit_count > 0) {
		uint8_t byte = (uint8_t)w->bit_buffer;
		png_writer_bytes(w, &byte, 1);
		w->bit_buffer >>= 8;
		w->bit_count = w->bit_count > 8 ? w->bit_count - 8u : 0u;
	}
	
	w->bit_buffer = 0;
}

static int png_write_chunk(FILE* file, const char* type, const uint8_t* data, const uint32_t size)
{
	uint8_t header[8] = {}, footer[4] = {};
	uint32_t crc = 0;
	png_write_u32(header, size);
	memcpy(header + 4, type, 4);
	crc = png_crc_update(0xFFFFFFFFu, header + 4, 4);
	crc = png_crc_update(crc, data, size);
	png_write_u32(footer, crc ^ 0xFFFFFFFFu);
	
	if (fwrite(header, 1, sizeof(header), file) != sizeof(header)) {
		return PNG_FILE_WRITE_FAILED;
	}
	
	if (size > 0 && fwrite(data, 1, size, file) != size) {
		return PNG_FILE_WRITE_FAILED;
	}
	
	if (fwrite(footer, 1, sizeof(footer), file) != sizeof(footer)) {
		return PNG_FILE_WRITE_FAILED;
	}
	
	return PNG_SUCCESS;
}

static int png_write_file(FILE* file, const uint32_t width, const uint32_t height, const uint8_t* idat, size_t idat_size)
{
	uint8_t ihdr[13] = {};
	int status = 0;
	
	if (fwrite(png_signature, 1, sizeof(png_signature), file) != sizeof(png_signature)) {
		return PNG_FILE_WRITE_FAILED;
	}
	
	png_write_u32(ihdr, width);
	png_write_u32(ihdr + 4, height);
	ihdr[8] = 8;
	ihdr[9] = PNG_COLOR_RGBA;
	ihdr[10] = 0;
	ihdr[11] = 0;
	ihdr[12] = 0;
	status = png_write_chunk(file, "IHDR", ihdr, sizeof(ihdr));
	
	if (status != PNG_SUCCESS) {
		return status;
	}
	
	do {
		const size_t n = idat_size < PNG_IDAT_CHUNK_SIZE ? idat_size : PNG_IDAT_CHUNK_SIZE;
		status = png_write_chunk(file, "IDAT", idat, (uint32_t)n);
		
		if (status != PNG_SUCCESS) {
			return status;
		}
		
		idat += n;
		idat_size -= n;
	} while (idat_size > 0);
	
	return png_write_chunk(file, "IEND", nullptr, 0);
}

