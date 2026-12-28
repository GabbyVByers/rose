
/*
 *   Source [map.c]
 */

#include "map.h"
#include <assert.h>
#include <float.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static constexpr uint32_t MAP_OCEAN = 0xFF640000u;
static constexpr uint32_t MAP_COLOR_COUNT = 1u << 24;
static constexpr uint32_t MAP_COLOR_MASK = MAP_COLOR_COUNT - 1u;
static constexpr uint32_t MAP_INITIAL_CAPACITY = 64u;

static constexpr uint32_t MAP_NO_PROVINCE = UINT32_MAX;
static constexpr uint32_t MAP_NO_PIECE = UINT32_MAX;
static constexpr uint32_t MAP_NO_POINT = UINT32_MAX;

static constexpr int MAP_SIDE_COUNT = 4;

static constexpr int map_direction_x[MAP_SIDE_COUNT] = { 1, 0, -1, 0 };
static constexpr int map_direction_y[MAP_SIDE_COUNT] = { 0, 1, 0, -1 };

typedef struct {
	int x;
	int y;
} map_pixel;

typedef struct {
	int left;
	int top;
	int right;
	int bottom;
} map_box;

typedef struct {
	uint32_t first;
	uint32_t count;
} map_range;

typedef struct {
	uint32_t province;
	uint32_t pixel_count;
	map_box box;
	MAP_Vertex2D center;
} map_piece;

typedef struct {
	MAP_Vertex2D point;
	bool pinned;
} map_mark;

typedef struct {
	const int width;
	const int height;
	uint32_t* const province_at;
	uint32_t* const piece_at;
	bool* const traced;
	struct { uint32_t* array; uint32_t count; uint32_t capacity; } colors;
	struct { uint32_t* array; uint32_t count; uint32_t capacity; } listed_by;
	struct { map_box* array; uint32_t count; uint32_t capacity; } boxes;
	struct { map_piece* array; uint32_t count; uint32_t capacity; } pieces;
	struct { uint32_t* array; uint32_t count; uint32_t capacity; } neighbours;
	struct { MAP_Vertex2D* array; uint32_t count; uint32_t capacity; } lines;
	struct { MAP_Vertex2D* array; uint32_t count; uint32_t capacity; } triangles;
	struct { map_mark* array; uint32_t count; uint32_t capacity; } marks;
	struct { MAP_Vertex2D* array; uint32_t count; uint32_t capacity; } points;
	struct { map_range* array; uint32_t count; uint32_t capacity; } loops;
	struct { MAP_Vertex2D* array; uint32_t count; uint32_t capacity; } ring;
	struct { map_pixel* array; uint32_t count; uint32_t capacity; } pixels;
} map_builder;

static void* map_allocated(void*);
static void* map_copied(const void*, size_t);
static void* map_reserved(void*, uint32_t, uint32_t*, size_t);
static bool map_inside(const map_builder*, int, int);
static size_t map_pixel_index(const map_builder*, int, int);
static uint32_t map_piece_index(const map_builder*, int, int);
static map_box map_extended(map_box, int, int);
static double map_turn(MAP_Vertex2D, MAP_Vertex2D, MAP_Vertex2D);
static bool map_same_point(MAP_Vertex2D, MAP_Vertex2D);
static void map_find_provinces(map_builder*, const uint32_t*);
static void map_find_pieces(map_builder*);
static void map_find_piece(map_builder*, uint32_t, int, int);
static void map_trace_piece(map_builder*, uint32_t);
static void map_trace_outline(map_builder*, uint32_t, uint32_t, int, int);
static void map_list_neighbour(map_builder*, uint32_t, int, int);
static void map_pin(map_builder*, float, float);
static void map_close_outline(map_builder*);
static void map_triangulate_piece(map_builder*);
static void map_cut_to_hole(map_builder*, map_range);
static uint32_t map_leftmost_point(const MAP_Vertex2D*, map_range);
static uint32_t map_nearest_cut(const map_builder*, MAP_Vertex2D);
static bool map_can_cut(const map_builder*, MAP_Vertex2D, uint32_t);
static bool map_on_open_segment(MAP_Vertex2D, MAP_Vertex2D, MAP_Vertex2D);
static bool map_segments_cross(MAP_Vertex2D, MAP_Vertex2D, MAP_Vertex2D, MAP_Vertex2D);
static bool map_is_ear(const map_builder*, MAP_Vertex2D, MAP_Vertex2D, MAP_Vertex2D);

/*
 *   API
 */

MAP MAP_Create(const uint32_t* const pixels, const uint32_t width, const uint32_t height)
{
	const size_t pixel_count = (size_t)width * (size_t)height;
	MAP map = { .width = width, .height = height, .provinces = { .array = nullptr, .count = 0 } };
	map_builder b = {
		.width = (int)width,
		.height = (int)height,
		.province_at = (uint32_t*)map_allocated(malloc(pixel_count * sizeof(uint32_t))),
		.piece_at = (uint32_t*)map_allocated(malloc(pixel_count * sizeof(uint32_t))),
		.traced = (bool*)map_allocated(calloc(pixel_count, sizeof(bool))),
	};
	uint32_t i = 0, piece = 0;
	map_find_provinces(&b, pixels);
	map_find_pieces(&b);
	map.provinces.count = b.colors.count;
	map.provinces.array = (MAP_Province*)map_allocated(calloc((size_t)map.provinces.count + 1u, sizeof(*map.provinces.array)));
	
	for (i = 0; i < map.provinces.count; i++) {
		MAP_Vertex2D center = { .x = 0.0f, .y = 0.0f };
		uint32_t largest = 0;
		b.neighbours.count = 0;
		b.lines.count = 0;
		b.triangles.count = 0;
		
		while (piece < b.pieces.count && b.pieces.array[piece].province == i) {
			map_trace_piece(&b, piece);
			map_triangulate_piece(&b);
			
			if (b.pieces.array[piece].pixel_count > largest) {
				largest = b.pieces.array[piece].pixel_count;
				center = b.pieces.array[piece].center;
			}
			
			piece++;
		}
		
		map.provinces.array[i] = (MAP_Province) {
			.system_color = b.colors.array[i],
			.system_center = center,
			.neighbours = {
				.array = (uint32_t*)map_copied(b.neighbours.array, b.neighbours.count * sizeof(*b.neighbours.array)),
				.count = b.neighbours.count,
			},
			.lines = {
				.vertices = (MAP_Vertex2D*)map_copied(b.lines.array, b.lines.count * sizeof(*b.lines.array)),
				.count = b.lines.count,
			},
			.triangles = {
				.vertices = (MAP_Vertex2D*)map_copied(b.triangles.array, b.triangles.count * sizeof(*b.triangles.array)),
				.count = b.triangles.count,
			},
		};
	}
	
	free(b.province_at);
	free(b.piece_at);
	free(b.traced);
	free(b.colors.array);
	free(b.listed_by.array);
	free(b.boxes.array);
	free(b.pieces.array);
	free(b.neighbours.array);
	free(b.lines.array);
	free(b.triangles.array);
	free(b.marks.array);
	free(b.points.array);
	free(b.loops.array);
	free(b.ring.array);
	free(b.pixels.array);
	return map;
}

void MAP_Destroy(MAP* const map)
{
	uint32_t i = 0;
	
	for (i = 0; i < map->provinces.count; i++) {
		free(map->provinces.array[i].neighbours.array);
		free(map->provinces.array[i].lines.vertices);
		free(map->provinces.array[i].triangles.vertices);
	}
	
	free(map->provinces.array);
	*map = (MAP) { .width = 0, .height = 0, .provinces = { .array = nullptr, .count = 0 } };
}

/*
 *   Internal
 */

static void* map_allocated(void* const memory)
{
	if (memory == nullptr) {
		fputs("out of memory\n", stderr);
		exit(EXIT_FAILURE);
	}
	
	return memory;
}

static void* map_copied(const void* const items, const size_t size)
{
	return (size > 0) ? memcpy(map_allocated(malloc(size)), items, size) : nullptr;
}

static void* map_reserved(void* const items, const uint32_t count, uint32_t* const capacity, const size_t size)
{
	if (count < *capacity) {
		return items;
	}
	
	*capacity = (*capacity > 0) ? (*capacity * 2u) : MAP_INITIAL_CAPACITY;
	return map_allocated(realloc(items, *capacity * size));
}

#define MAP_PUSH(list, ...) ((list)->array = (typeof((list)->array))map_reserved((list)->array, (list)->count, &(list)->capacity, sizeof(*(list)->array)), (list)->array[(list)->count++] = (__VA_ARGS__))

static bool map_inside(const map_builder* const b, const int x, const int y)
{
	return x >= 0 && y >= 0 && x < b->width && y < b->height;
}

static size_t map_pixel_index(const map_builder* const b, const int x, const int y)
{
	return (size_t)y * (size_t)b->width + (size_t)x;
}

static uint32_t map_piece_index(const map_builder* const b, const int x, const int y)
{
	return map_inside(b, x, y) ? b->piece_at[map_pixel_index(b, x, y)] : MAP_NO_PIECE;
}

static map_box map_extended(const map_box box, const int x, const int y)
{
	return (map_box) {
		.left = (x < box.left) ? x : box.left,
		.top = (y < box.top) ? y : box.top,
		.right = (x > box.right) ? x : box.right,
		.bottom = (y > box.bottom) ? y : box.bottom,
	};
}

static double map_turn(const MAP_Vertex2D a, const MAP_Vertex2D b, const MAP_Vertex2D c)
{
	return ((double)b.x - a.x) * ((double)c.y - b.y) - ((double)b.y - a.y) * ((double)c.x - b.x);
}

static bool map_same_point(const MAP_Vertex2D a, const MAP_Vertex2D b)
{
	return a.x == b.x && a.y == b.y;
}

static void map_find_provinces(map_builder* const b, const uint32_t* const pixels)
{
	uint32_t* const numbers = (uint32_t*)map_allocated(calloc(MAP_COLOR_COUNT, sizeof(*numbers)));
	int x = 0, y = 0;
	
	for (y = 0; y < b->height; y++) {
		for (x = 0; x < b->width; x++) {
			const size_t at = map_pixel_index(b, x, y);
			const uint32_t color = pixels[at];
			b->piece_at[at] = MAP_NO_PIECE;
			
			if (color == MAP_OCEAN) {
				b->province_at[at] = MAP_NO_PROVINCE;
			}
			
			else {
				uint32_t* const number = &numbers[color & MAP_COLOR_MASK];
				
				if (*number == 0) {
					MAP_PUSH(&b->colors, color);
					MAP_PUSH(&b->listed_by, MAP_NO_PROVINCE);
					MAP_PUSH(&b->boxes, (map_box) { .left = x, .top = y, .right = x, .bottom = y });
					*number = b->colors.count;
				}
				
				b->province_at[at] = *number - 1u;
				b->boxes.array[*number - 1u] = map_extended(b->boxes.array[*number - 1u], x, y);
			}
		}
	}
	
	free(numbers);
}

static void map_find_pieces(map_builder* const b)
{
	uint32_t i = 0;
	
	for (i = 0; i < b->boxes.count; i++) {
		const map_box box = b->boxes.array[i];
		int x = 0, y = 0;
		
		for (y = box.top; y <= box.bottom; y++) {
			for (x = box.left; x <= box.right; x++) {
				const size_t at = map_pixel_index(b, x, y);
				
				if (b->province_at[at] == i && b->piece_at[at] == MAP_NO_PIECE) {
					map_find_piece(b, i, x, y);
				}
			}
		}
	}
}

static void map_find_piece(map_builder* const b, const uint32_t province, const int x, const int y)
{
	const uint32_t self = b->pieces.count;
	map_box box = { .left = x, .top = y, .right = x, .bottom = y };
	uint64_t sum_x = 0, sum_y = 0;
	uint32_t i = 0;
	int side = 0;
	b->pixels.count = 0;
	b->piece_at[map_pixel_index(b, x, y)] = self;
	MAP_PUSH(&b->pixels, (map_pixel) { .x = x, .y = y });
	
	for (i = 0; i < b->pixels.count; i++) {
		const map_pixel pixel = b->pixels.array[i];
		box = map_extended(box, pixel.x, pixel.y);
		sum_x += (uint64_t)pixel.x;
		sum_y += (uint64_t)pixel.y;
		
		for (side = 0; side < MAP_SIDE_COUNT; side++) {
			const map_pixel next = { .x = pixel.x + map_direction_x[side], .y = pixel.y + map_direction_y[side] };
			
			if (map_inside(b, next.x, next.y)) {
				const size_t at = map_pixel_index(b, next.x, next.y);
				
				if (b->province_at[at] == province && b->piece_at[at] == MAP_NO_PIECE) {
					b->piece_at[at] = self;
					MAP_PUSH(&b->pixels, next);
				}
			}
		}
	}
	
	MAP_PUSH(&b->pieces, (map_piece) {
		.province = province,
		.pixel_count = b->pixels.count,
		.box = box,
		.center = {
			.x = (float)((double)sum_x / (double)b->pixels.count + 0.5),
			.y = (float)((double)sum_y / (double)b->pixels.count + 0.5),
		},
	});
}

static void map_trace_piece(map_builder* const b, const uint32_t self)
{
	const map_piece piece = b->pieces.array[self];
	int x = 0, y = 0;
	b->points.count = 0;
	b->loops.count = 0;
	
	for (y = piece.box.top; y <= piece.box.bottom; y++) {
		for (x = piece.box.left; x <= piece.box.right; x++) {
			const bool top_side = map_piece_index(b, x, y) == self && map_piece_index(b, x, y - 1) != self;
			
			if (top_side && !b->traced[map_pixel_index(b, x, y)]) {
				map_trace_outline(b, piece.province, self, x, y);
			}
		}
	}
}

static void map_trace_outline(map_builder* const b, const uint32_t province, const uint32_t self,
	const int start_x, const int start_y)
{
	int x = start_x, y = start_y, side = 0;
	b->marks.count = 0;
	
	do {
		const int left = (side + MAP_SIDE_COUNT - 1) % MAP_SIDE_COUNT;
		const int right = (side + 1) % MAP_SIDE_COUNT;
		const map_pixel forward = { .x = map_direction_x[side], .y = map_direction_y[side] };
		const map_pixel outward = { .x = map_direction_x[left], .y = map_direction_y[left] };
		const uint32_t beside = map_piece_index(b, x + outward.x, y + outward.y);
		const uint32_t ahead = map_piece_index(b, x + forward.x, y + forward.y);
		const uint32_t across = map_piece_index(b, x + outward.x + forward.x, y + outward.y + forward.y);
		const MAP_Vertex2D middle = {
			.x = (float)x + 0.5f + 0.5f * (float)outward.x,
			.y = (float)y + 0.5f + 0.5f * (float)outward.y,
		};
		const MAP_Vertex2D corner = {
			.x = middle.x + 0.5f * (float)forward.x,
			.y = middle.y + 0.5f * (float)forward.y,
		};
		
		if (side == 0) {
			b->traced[map_pixel_index(b, x, y)] = true;
		}
		
		map_list_neighbour(b, province, x + outward.x, y + outward.y);
		MAP_PUSH(&b->marks, (map_mark) { .point = middle, .pinned = false });
		
		if (ahead == self && across == self) {
			x += outward.x + forward.x;
			y += outward.y + forward.y;
			side = left;
		}
		
		else if (ahead == self) {
			if (beside != across) {
				map_pin(b, corner.x, corner.y);
			}
			
			x += forward.x;
			y += forward.y;
		}
		
		else {
			if (beside != ahead || (across != beside && across != self)) {
				if (across == self) {
					map_pin(b, corner.x - 0.25f * (float)(forward.x + outward.x), corner.y - 0.25f * (float)(forward.y + outward.y));
				}
				
				else if (beside == ahead && beside != MAP_NO_PIECE) {
					const float dx = 0.25f * (float)(forward.x - outward.x);
					const float dy = 0.25f * (float)(forward.y - outward.y);
					map_pin(b, corner.x - dx, corner.y - dy);
					map_pin(b, corner.x + dx, corner.y + dy);
				}
				
				else {
					map_pin(b, corner.x, corner.y);
				}
			}
			
			side = right;
		}
	} while (x != start_x || y != start_y || side != 0);
	
	map_close_outline(b);
}

static void map_list_neighbour(map_builder* const b, const uint32_t self, const int x, const int y)
{
	if (y >= 0 && y < b->height) {
		const uint32_t other = b->province_at[map_pixel_index(b, (x + b->width) % b->width, y)];
		
		if (other != MAP_NO_PROVINCE && other != self && b->listed_by.array[other] != self) {
			b->listed_by.array[other] = self;
			MAP_PUSH(&b->neighbours, other);
		}
	}
}

static void map_pin(map_builder* const b, const float x, const float y)
{
	MAP_PUSH(&b->marks, (map_mark) { .point = { .x = x, .y = y }, .pinned = true });
}

static void map_close_outline(map_builder* const b)
{
	const uint32_t first = b->points.count, count = b->marks.count;
	uint32_t i = 0;
	
	for (i = 0; i < count; i++) {
		const map_mark mark = b->marks.array[i];
		const MAP_Vertex2D previous = b->marks.array[(i + count - 1u) % count].point;
		const MAP_Vertex2D next = b->marks.array[(i + 1u) % count].point;
		
		if (mark.pinned || map_turn(previous, mark.point, next) != 0.0) {
			MAP_PUSH(&b->points, mark.point);
		}
	}
	
	for (i = first; i < b->points.count; i++) {
		MAP_PUSH(&b->lines, b->points.array[i]);
		MAP_PUSH(&b->lines, b->points.array[(i + 1u < b->points.count) ? (i + 1u) : first]);
	}
	
	MAP_PUSH(&b->loops, (map_range) { .first = first, .count = b->points.count - first });
}

static void map_triangulate_piece(map_builder* const b)
{
	const MAP_Vertex2D* const points = b->points.array;
	map_range* const loops = b->loops.array;
	uint32_t i = 0, k = 0, before = 0, rejected = 0;
	b->ring.count = 0;
	
	for (i = 0; i < loops[0].count; i++) {
		MAP_PUSH(&b->ring, points[i]);
	}
	
	for (i = 1; i < b->loops.count; i++) {
		for (k = i + 1u; k < b->loops.count; k++) {
			if (points[map_leftmost_point(points, loops[k])].x < points[map_leftmost_point(points, loops[i])].x) {
				const map_range swapped = loops[i];
				loops[i] = loops[k];
				loops[k] = swapped;
			}
		}
		
		map_cut_to_hole(b, loops[i]);
	}
	
	while (b->ring.count > 2 && rejected <= b->ring.count) {
		MAP_Vertex2D* const ring = b->ring.array;
		const uint32_t count = b->ring.count, tip = (before + 1u) % count, after = (before + 2u) % count;
		
		if (map_is_ear(b, ring[before], ring[tip], ring[after])) {
			MAP_PUSH(&b->triangles, ring[before]);
			MAP_PUSH(&b->triangles, ring[tip]);
			MAP_PUSH(&b->triangles, ring[after]);
			memmove(&ring[tip], &ring[tip + 1u], (count - tip - 1u) * sizeof(*ring));
			b->ring.count--;
			before = tip % b->ring.count;
			rejected = 0;
		}
		
		else {
			before = tip;
			rejected++;
		}
	}
	
	assert(b->ring.count <= 2);
}

static void map_cut_to_hole(map_builder* const b, const map_range hole)
{
	const MAP_Vertex2D* const points = b->points.array;
	const uint32_t start = map_leftmost_point(points, hole);
	const uint32_t best = map_nearest_cut(b, points[start]);
	const uint32_t added = hole.count + 2u, tail = b->ring.count - best - 1u;
	uint32_t i = 0;
	assert(best != MAP_NO_POINT);
	
	for (i = 0; i < added; i++) {
		MAP_PUSH(&b->ring, (MAP_Vertex2D) { .x = 0.0f, .y = 0.0f });
	}
	
	memmove(&b->ring.array[best + 1u + added], &b->ring.array[best + 1u], tail * sizeof(*b->ring.array));
	
	for (i = 0; i <= hole.count; i++) {
		b->ring.array[best + 1u + i] = points[hole.first + (start - hole.first + i) % hole.count];
	}
	
	b->ring.array[best + added] = b->ring.array[best];
}

static uint32_t map_leftmost_point(const MAP_Vertex2D* const points, const map_range loop)
{
	uint32_t leftmost = loop.first, i = 0;
	
	for (i = loop.first; i < loop.first + loop.count; i++) {
		if (points[i].x < points[leftmost].x) {
			leftmost = i;
		}
	}
	
	return leftmost;
}

static uint32_t map_nearest_cut(const map_builder* const b, const MAP_Vertex2D from)
{
	uint32_t best = MAP_NO_POINT, i = 0;
	double best_distance = DBL_MAX;
	
	for (i = 0; i < b->ring.count; i++) {
		const MAP_Vertex2D to = b->ring.array[i];
		const double dx = (double)to.x - from.x, dy = (double)to.y - from.y;
		const double distance = dx * dx + dy * dy;
		
		if (to.x < from.x && distance < best_distance && map_can_cut(b, from, i)) {
			best = i;
			best_distance = distance;
		}
	}
	
	return best;
}

static bool map_can_cut(const map_builder* const b, const MAP_Vertex2D from, const uint32_t i)
{
	const MAP_Vertex2D* const ring = b->ring.array;
	const uint32_t count = b->ring.count;
	const MAP_Vertex2D to = ring[i];
	const MAP_Vertex2D before = ring[(i + count - 1u) % count];
	const MAP_Vertex2D after = ring[(i + 1u) % count];
	const bool right_of_before = map_turn(before, to, from) > 0.0;
	const bool right_of_after = map_turn(to, after, from) > 0.0;
	const bool convex = map_turn(before, to, after) >= 0.0;
	uint32_t k = 0;
	
	if (convex ? !(right_of_before && right_of_after) : !(right_of_before || right_of_after)) {
		return false;
	}
	
	for (k = 0; k < count; k++) {
		const MAP_Vertex2D c = ring[k], d = ring[(k + 1u) % count];
		
		if (map_on_open_segment(from, to, c) || map_segments_cross(from, to, c, d)) {
			return false;
		}
	}
	
	return true;
}

static bool map_on_open_segment(const MAP_Vertex2D a, const MAP_Vertex2D b, const MAP_Vertex2D p)
{
	const double along = ((double)p.x - a.x) * ((double)b.x - a.x) + ((double)p.y - a.y) * ((double)b.y - a.y);
	const double whole = ((double)b.x - a.x) * ((double)b.x - a.x) + ((double)b.y - a.y) * ((double)b.y - a.y);
	return map_turn(a, b, p) == 0.0 && along > 0.0 && along < whole;
}

static bool map_segments_cross(const MAP_Vertex2D a, const MAP_Vertex2D b, const MAP_Vertex2D c, const MAP_Vertex2D d)
{
	return map_turn(a, b, c) * map_turn(a, b, d) < 0.0 && map_turn(c, d, a) * map_turn(c, d, b) < 0.0;
}

static bool map_is_ear(const map_builder* const b, const MAP_Vertex2D a, const MAP_Vertex2D tip, const MAP_Vertex2D c)
{
	uint32_t i = 0;
	
	if (map_turn(a, tip, c) <= 0.0) {
		return false;
	}
	
	for (i = 0; i < b->ring.count; i++) {
		const MAP_Vertex2D p = b->ring.array[i];
		const bool covered = map_turn(a, tip, p) >= 0.0 && map_turn(tip, c, p) >= 0.0 && map_turn(c, a, p) >= 0.0;
		
		if (covered && !map_same_point(p, a) && !map_same_point(p, tip) && !map_same_point(p, c)) {
			return false;
		}
	}
	
	return true;
}

