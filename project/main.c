
/*
 *   Source [main.c]
 */

#include "rose.h"
#include "stdio.h"
#include "stdlib.h"

constexpr static ROSE_Color CLEAR_COLOR = ROSE_COLOR_RGBA(50, 50, 50, 255);

constexpr static unsigned CHESS_SQUARES_PER_COLUMN  = 8u;
constexpr static unsigned CHESS_SQUARES_PER_BOARD   = 64u;
constexpr static unsigned CHESS_SQUARE_PIXEL_SIZE   = 64u;
constexpr static float    CHESS_BOARD_SCALE         = 3.0f;
constexpr static unsigned CHESS_BOARD_PIXEL_SIZE    = 256u;
constexpr static unsigned CHESS_PIECE_PIXEL_SIZE    = 220u;

constexpr static uint8_t CHESS_NULL_PIECE     = 0b00000000;
constexpr static uint8_t CHESS_PIECE_MASK     = 0b00001111;

constexpr static unsigned CHESS_VALUE_KING    = 1'000'000;
constexpr static unsigned CHESS_VALUE_QUEEN   = 9;
constexpr static unsigned CHESS_VALUE_ROOK    = 5;
constexpr static unsigned CHESS_VALUE_BISHOP  = 3;
constexpr static unsigned CHESS_VALUE_HORSE   = 3;
constexpr static unsigned CHESS_VALUE_PAWN    = 1;

constexpr static uint8_t CHESS_WHITE_KING     = 0b00000001;
constexpr static uint8_t CHESS_WHITE_QUEEN    = 0b00000010;
constexpr static uint8_t CHESS_WHITE_ROOK     = 0b00000011;
constexpr static uint8_t CHESS_WHITE_BISHOP   = 0b00000100;
constexpr static uint8_t CHESS_WHITE_HORSE    = 0b00000101;
constexpr static uint8_t CHESS_WHITE_PAWN     = 0b00000110;
constexpr static uint8_t CHESS_BLACK_KING     = 0b00001001;
constexpr static uint8_t CHESS_BLACK_QUEEN    = 0b00001010;
constexpr static uint8_t CHESS_BLACK_ROOK     = 0b00001011;
constexpr static uint8_t CHESS_BLACK_BISHOP   = 0b00001100;
constexpr static uint8_t CHESS_BLACK_HORSE    = 0b00001101;
constexpr static uint8_t CHESS_BLACK_PAWN     = 0b00001110;

enum {
	CHESS_SPRITE_INDEX_WHITE_KING,
	CHESS_SPRITE_INDEX_WHITE_QUEEN,
	CHESS_SPRITE_INDEX_WHITE_ROOK,
	CHESS_SPRITE_INDEX_WHITE_BISHOP,
	CHESS_SPRITE_INDEX_WHITE_HORSE,
	CHESS_SPRITE_INDEX_WHITE_PAWN,
	CHESS_SPRITE_INDEX_BLACK_KING,
	CHESS_SPRITE_INDEX_BLACK_QUEEN,
	CHESS_SPRITE_INDEX_BLACK_ROOK,
	CHESS_SPRITE_INDEX_BLACK_BISHOP,
	CHESS_SPRITE_INDEX_BLACK_HORSE,
	CHESS_SPRITE_INDEX_BLACK_PAWN,
	CHESS_SPRITE_COUNT,
};

const static char* chessmen_assets[CHESS_SPRITE_COUNT] = {
	[CHESS_SPRITE_INDEX_WHITE_KING]   = "assets/textures/chessmen/wking.png",
	[CHESS_SPRITE_INDEX_WHITE_QUEEN]  = "assets/textures/chessmen/wqueen.png",
	[CHESS_SPRITE_INDEX_WHITE_ROOK]   = "assets/textures/chessmen/wrook.png",
	[CHESS_SPRITE_INDEX_WHITE_BISHOP] = "assets/textures/chessmen/wbishop.png",
	[CHESS_SPRITE_INDEX_WHITE_HORSE]  = "assets/textures/chessmen/whorse.png",
	[CHESS_SPRITE_INDEX_WHITE_PAWN]   = "assets/textures/chessmen/wpawn.png",
	[CHESS_SPRITE_INDEX_BLACK_KING]   = "assets/textures/chessmen/bking.png",
	[CHESS_SPRITE_INDEX_BLACK_QUEEN]  = "assets/textures/chessmen/bqueen.png",
	[CHESS_SPRITE_INDEX_BLACK_ROOK]   = "assets/textures/chessmen/brook.png",
	[CHESS_SPRITE_INDEX_BLACK_BISHOP] = "assets/textures/chessmen/bbishop.png",
	[CHESS_SPRITE_INDEX_BLACK_HORSE]  = "assets/textures/chessmen/bhorse.png",
	[CHESS_SPRITE_INDEX_BLACK_PAWN]   = "assets/textures/chessmen/bpawn.png",
};

typedef struct CHESS_BoardState {
	uint8_t board[CHESS_SQUARES_PER_BOARD];
	uint32_t flags;
} CHESS_BoardState;

typedef struct CHESS_RenderAssets {
	ROSE_Sprite* chessboard;
	ROSE_Sprite* chessmen[CHESS_SPRITE_COUNT];
	ROSE_Texture* tchessboard;
	ROSE_Texture* tchessmen[CHESS_SPRITE_COUNT];
} CHESS_RenderAssets;

static CHESS_RenderAssets* CHESS_RenderAssetsCreate(void)
{
	ROSE_Image*   ichessboard = ROSE_ImageLoadPNG("assets/textures/chessboard/chessboard.png");
	ROSE_Texture* tchessboard = ROSE_TextureCreate(ichessboard, ROSE_TEXTURE_DEFAULT);
	ROSE_Sprite*  chessboard  = ROSE_SpriteCreate(tchessboard);
	ROSE_ImageDestroy(ichessboard);
	
	CHESS_RenderAssets* assets = calloc((size_t)1u, sizeof(CHESS_RenderAssets));
	
	(*assets) = (CHESS_RenderAssets) {
		.chessboard = chessboard,
		.tchessboard = tchessboard,
	};
	
	constexpr ROSE_TextureOptions sprite_options = {
		.filter  = ROSE_FILTER_LINEAR,
		.wrap    = ROSE_WRAP_CLAMP,
		.mipmaps = false,
	};
	
	for (unsigned i = 0; i < CHESS_SPRITE_COUNT; i++) {
		const char* asset = chessmen_assets[i];
		ROSE_Image* image = ROSE_ImageLoadPNG(asset);
		ROSE_Texture* texture = ROSE_TextureCreate(image, sprite_options);
		ROSE_Sprite* sprite = ROSE_SpriteCreate(texture);
		assets->chessmen[i] = sprite;
		assets->tchessmen[i] = texture;
		ROSE_ImageDestroy(image);
	}
	
	return assets;
}

static void CHESS_RenderAssetsDestroy(CHESS_RenderAssets* assets)
{
	ROSE_SpriteDestroy(assets->chessboard);
	ROSE_TextureDestroy(assets->tchessboard);
	
	for (unsigned i = 0; i < CHESS_SPRITE_COUNT; i++) {
		ROSE_SpriteDestroy(assets->chessmen[i]);
		ROSE_TextureDestroy(assets->tchessmen[i]);
	}
	
	free(assets);
}

static CHESS_BoardState* CHESS_BoardStateCreate(void)
{
	CHESS_BoardState* board = calloc((size_t)1u, sizeof(CHESS_BoardState));
	
	(*board) = (CHESS_BoardState) {
		.board = {
			[0]  = CHESS_WHITE_ROOK,
			[1]  = CHESS_WHITE_HORSE,
			[2]  = CHESS_WHITE_BISHOP,
			[3]  = CHESS_WHITE_QUEEN,
			[4]  = CHESS_WHITE_KING,
			[5]  = CHESS_WHITE_BISHOP,
			[6]  = CHESS_WHITE_HORSE,
			[7]  = CHESS_WHITE_ROOK,
			[8]  = CHESS_WHITE_PAWN,
			[9]  = CHESS_WHITE_PAWN,
			[10] = CHESS_WHITE_PAWN,
			[11] = CHESS_WHITE_PAWN,
			[12] = CHESS_WHITE_PAWN,
			[13] = CHESS_WHITE_PAWN,
			[14] = CHESS_WHITE_PAWN,
			[15] = CHESS_WHITE_PAWN,
			[48] = CHESS_BLACK_PAWN,
			[49] = CHESS_BLACK_PAWN,
			[50] = CHESS_BLACK_PAWN,
			[51] = CHESS_BLACK_PAWN,
			[52] = CHESS_BLACK_PAWN,
			[53] = CHESS_BLACK_PAWN,
			[54] = CHESS_BLACK_PAWN,
			[55] = CHESS_BLACK_PAWN,
			[56] = CHESS_BLACK_ROOK,
			[57] = CHESS_BLACK_HORSE,
			[58] = CHESS_BLACK_BISHOP,
			[59] = CHESS_BLACK_QUEEN,
			[60] = CHESS_BLACK_KING,
			[61] = CHESS_BLACK_BISHOP,
			[62] = CHESS_BLACK_HORSE,
			[63] = CHESS_BLACK_ROOK,
		},
		.flags = {},
	};
	
	return board;
}

static void CHESS_BoardStateDestroy(CHESS_BoardState* board)
{
	free(board);
}

static unsigned CHESS_SpriteIndex(const uint8_t piece)
{
	switch (piece & CHESS_PIECE_MASK) {
		case (CHESS_WHITE_KING):   { return CHESS_SPRITE_INDEX_WHITE_KING;   }
		case (CHESS_WHITE_QUEEN):  { return CHESS_SPRITE_INDEX_WHITE_QUEEN;  }
		case (CHESS_WHITE_ROOK):   { return CHESS_SPRITE_INDEX_WHITE_ROOK;   }
		case (CHESS_WHITE_BISHOP): { return CHESS_SPRITE_INDEX_WHITE_BISHOP; }
		case (CHESS_WHITE_HORSE):  { return CHESS_SPRITE_INDEX_WHITE_HORSE;  }
		case (CHESS_WHITE_PAWN):   { return CHESS_SPRITE_INDEX_WHITE_PAWN;   }
		case (CHESS_BLACK_KING):   { return CHESS_SPRITE_INDEX_BLACK_KING;   }
		case (CHESS_BLACK_QUEEN):  { return CHESS_SPRITE_INDEX_BLACK_QUEEN;  }
		case (CHESS_BLACK_ROOK):   { return CHESS_SPRITE_INDEX_BLACK_ROOK;   }
		case (CHESS_BLACK_BISHOP): { return CHESS_SPRITE_INDEX_BLACK_BISHOP; }
		case (CHESS_BLACK_HORSE):  { return CHESS_SPRITE_INDEX_BLACK_HORSE;  }
		case (CHESS_BLACK_PAWN):   { return CHESS_SPRITE_INDEX_BLACK_PAWN;   }
		default: abort();
	}
}

static bool CHESS_RenderBoard(CHESS_RenderAssets* assets, CHESS_BoardState* board)
{
	const ROSE_Sprite* chessboard = assets->chessboard;
	ROSE_Draw2D draw_board = ROSE_DRAW2D_DEFAULT;
	ROSE_Sprite** chessmen = assets->chessmen;
	
	constexpr float board_size = (float)CHESS_BOARD_PIXEL_SIZE * CHESS_BOARD_SCALE;
	constexpr float square_stride = ((float)CHESS_SQUARE_PIXEL_SIZE * CHESS_BOARD_SCALE) / 2.0f;
	const ROSE_Vec2 screen_size = ROSE_WindowSize();
	const float xpos = (screen_size.x - board_size) / 2.0f;
	const float ypos = (screen_size.y - board_size) / 2.0f;
	draw_board.position = (ROSE_Vec2) { .x = xpos, .y = ypos };
	draw_board.scale = CHESS_BOARD_SCALE;
	
	ROSE_SpriteDraw(chessboard, draw_board);
	
	const ROSE_Vec2 mouse_position = ROSE_MousePosition();
	int mouse_board_xpos = (int)mouse_position.x;
	int mouse_board_ypos = (int)mouse_position.y;
	mouse_board_xpos -= (int)draw_board.position.x;
	mouse_board_ypos -= (int)draw_board.position.y;
	
	const int mouse_file =
		((0 <= mouse_board_xpos) && (mouse_board_xpos < (int)board_size)) ?
		(mouse_board_xpos / (int)square_stride) : (-1);
	
	const int mouse_rank =
		((0 <= mouse_board_ypos) && (mouse_board_ypos < (int)board_size)) ?
		((int)CHESS_SQUARES_PER_COLUMN - 1) - (mouse_board_ypos / (int)square_stride) : (-1);
	
	const bool mouse_over_board = 
		(mouse_rank != -1) &&
		(mouse_file != -1);
	
	const unsigned mouse_square = (mouse_rank * CHESS_SQUARES_PER_COLUMN) + mouse_file;
	static uint8_t hand_piece = CHESS_NULL_PIECE;
	static int hand_square = -1;
	
	if (ROSE_MousePressed(ROSE_MOUSE_LEFT)) {
		if (mouse_over_board) {
			hand_square = (int)mouse_square;
			hand_piece = board->board[hand_square];
			board->board[hand_square] = CHESS_NULL_PIECE;
		}
	}
	
	if (ROSE_MouseReleased(ROSE_MOUSE_LEFT)) {
		if (hand_piece != CHESS_NULL_PIECE) {
			if (mouse_over_board) {
				board->board[mouse_square] = hand_piece;
			} else {
				board->board[hand_square] = hand_piece;
			}
		}
		
	}
	
	if (!ROSE_MousePressing(ROSE_MOUSE_LEFT)) {
		hand_piece = CHESS_NULL_PIECE;
		hand_square = -1;
	}
	
	for (unsigned file = 0; file < CHESS_SQUARES_PER_COLUMN; file++) {
		for (unsigned rank = 0; rank < CHESS_SQUARES_PER_COLUMN; rank++) {
			const unsigned square = (rank * CHESS_SQUARES_PER_COLUMN) + file;
			const uint8_t piece = board->board[square];
			
			if (piece == CHESS_NULL_PIECE) {
				continue;
			}
			
			const unsigned sprite_index = CHESS_SpriteIndex(piece);
			const ROSE_Sprite* sprite = assets->chessmen[sprite_index];
			ROSE_Draw2D draw = ROSE_DRAW2D_DEFAULT;
			
			draw.position = (ROSE_Vec2) {
				.x = draw_board.position.x,
				.y = draw_board.position.y + ((float)CHESS_BOARD_PIXEL_SIZE * CHESS_BOARD_SCALE),
			};
			
			draw.position.x += ((float)file * square_stride);
			draw.position.y -= ((float)(rank + 1) * square_stride);
			draw.scale = ((float)CHESS_BOARD_PIXEL_SIZE / (float)CHESS_SQUARES_PER_COLUMN);
			draw.scale /= (float)CHESS_PIECE_PIXEL_SIZE;
			draw.scale *= CHESS_BOARD_SCALE;
			
			ROSE_SpriteDraw(sprite, draw);
		}
	}
	
	if (hand_piece != CHESS_NULL_PIECE) {
		const unsigned index = CHESS_SpriteIndex(hand_piece);
		const ROSE_Sprite* sprite = assets->chessmen[index];
		
		ROSE_Draw2D draw = ROSE_DRAW2D_DEFAULT;
		draw.scale = ((float)CHESS_BOARD_PIXEL_SIZE / (float)CHESS_SQUARES_PER_COLUMN);
		draw.scale /= (float)CHESS_PIECE_PIXEL_SIZE;
		draw.scale *= CHESS_BOARD_SCALE;
		draw.position.x = (float)mouse_position.x - (draw.scale * ((float)CHESS_PIECE_PIXEL_SIZE / 2.0f));
		draw.position.y = (float)mouse_position.y - (draw.scale * ((float)CHESS_PIECE_PIXEL_SIZE / 2.0f));
		
		ROSE_SpriteDraw(sprite, draw);
	}
	
	return false; // stub
}

int main(void)
{
	ROSE_Init("Chess Engine", 1920, 1080);
	ROSE_WindowVSync(true);
	
	CHESS_BoardState* board = CHESS_BoardStateCreate();
	CHESS_RenderAssets* assets = CHESS_RenderAssetsCreate();
	
	while (ROSE_WindowIsOpen()) {
		ROSE_WindowClearFrame(CLEAR_COLOR);
		CHESS_RenderBoard(assets, board);
		ROSE_WindowRenderFrame();
	}
	
	CHESS_BoardStateDestroy(board);
	CHESS_RenderAssetsDestroy(assets);
	
	ROSE_Quit();
}

