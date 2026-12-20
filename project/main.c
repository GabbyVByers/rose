
/*
 *   Source [main.c]
 */

#include "rose.h"
#include "stdio.h"
#include "stdlib.h"

//#define CHESS_ENGINE
#ifdef CHESS_ENGINE

constexpr static ROSE_Color CLEAR_COLOR = ROSE_COLOR_RGBA(50, 50, 50, 255);

constexpr static unsigned CHESS_SQUARES_PER_COLUMN = 8u;
constexpr static unsigned CHESS_SQUARES_PER_BOARD  = 64u;
constexpr static unsigned CHESS_PIECE_PIXEL_SIZE   = 200u;
constexpr static unsigned CHESS_BOARD_PIXEL_SIZE   = 256u;
constexpr static unsigned CHESS_SQUARE_PIXEL_SIZE  = 64u;
constexpr static float    CHESS_BOARD_INIT_SCALE   = 3.5f;

constexpr static uint8_t CHESS_WHITE_KING    = 0b00000001;
constexpr static uint8_t CHESS_WHITE_QUEEN   = 0b00000010;
constexpr static uint8_t CHESS_WHITE_ROOK    = 0b00000011;
constexpr static uint8_t CHESS_WHITE_BISHOP  = 0b00000100;
constexpr static uint8_t CHESS_WHITE_HORSE   = 0b00000101;
constexpr static uint8_t CHESS_WHITE_PAWN    = 0b00000110;
constexpr static uint8_t CHESS_BLACK_KING    = 0b00001001;
constexpr static uint8_t CHESS_BLACK_QUEEN   = 0b00001010;
constexpr static uint8_t CHESS_BLACK_ROOK    = 0b00001011;
constexpr static uint8_t CHESS_BLACK_BISHOP  = 0b00001100;
constexpr static uint8_t CHESS_BLACK_HORSE   = 0b00001101;
constexpr static uint8_t CHESS_BLACK_PAWN    = 0b00001110;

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

typedef struct CHESS_RenderState {
	ROSE_Sprite* chessboard;
	ROSE_Sprite* chessmen[CHESS_SPRITE_COUNT];
	ROSE_Texture* tchessboard;
	ROSE_Texture* tchessmen[CHESS_SPRITE_COUNT];
	ROSE_Vec2 chessboard_position;
	float chessboard_scale;
} CHESS_RenderState;

static CHESS_RenderState* CHESS_RenderStateCreate(void)
{
	ROSE_Image*   ichessboard = ROSE_ImageLoadPNG("assets/textures/chessboard/chessboard.png");
	ROSE_Texture* tchessboard = ROSE_TextureCreate(ichessboard, ROSE_TEXTURE_DEFAULT);
	ROSE_Sprite*  chessboard  = ROSE_SpriteCreate(tchessboard);
	ROSE_ImageDestroy(ichessboard);
	
	CHESS_RenderState* render = calloc((size_t)1u, sizeof(CHESS_RenderState));
	
	(*render) = (CHESS_RenderState) {
		.chessboard = chessboard,
		.tchessboard = tchessboard,
		.chessboard_scale = CHESS_BOARD_INIT_SCALE,
	};
	
	for (unsigned i = 0; i < CHESS_SPRITE_COUNT; i++) {
		const char* asset = chessmen_assets[i];
		ROSE_Image* image = ROSE_ImageLoadPNG(asset);
		ROSE_Texture* texture = ROSE_TextureCreate(image, ROSE_TEXTURE_DEFAULT);
		ROSE_Sprite* sprite = ROSE_SpriteCreate(texture);
		render->chessmen[i] = sprite;
		render->tchessmen[i] = texture;
		ROSE_ImageDestroy(image);
	}
	
	return render;
}

static void CHESS_RenderStateDestroy(CHESS_RenderState* render)
{
	ROSE_SpriteDestroy(render->chessboard);
	ROSE_TextureDestroy(render->tchessboard);
	
	for (unsigned i = 0; i < CHESS_SPRITE_COUNT; i++) {
		ROSE_SpriteDestroy(render->chessmen[i]);
		ROSE_TextureDestroy(render->tchessmen[i]);
	}
	
	free(render);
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

static bool CHESS_RenderBoard(CHESS_RenderState* render, CHESS_BoardState* board)
{
	ROSE_Sprite*  chessboard = render->chessboard;
	ROSE_Sprite** chessmen   = render->chessmen;
	
	ROSE_Draw2D draw_chessboard = ROSE_DRAW2D_DEFAULT;
	draw_chessboard.scale    = render->chessboard_scale;
	draw_chessboard.position = render->chessboard_position;
	
	ROSE_SpriteDraw(chessboard, draw_chessboard);
}

int main(void)
{
	ROSE_Init("Chess Engine", 1920, 1080);
	
	const ROSE_Vec2 size = ROSE_WindowSize();
	fprintf(stdout, "w: %f h: %f\n", size.x, size.y);
	
	CHESS_BoardState*  board  = CHESS_BoardStateCreate();
	CHESS_RenderState* render = CHESS_RenderStateCreate();
	
	while (ROSE_WindowIsOpen()) {
		ROSE_FrameClear(CLEAR_COLOR);
		CHESS_RenderBoard(render, board);
		ROSE_FrameRender();
	}
	
	CHESS_BoardStateDestroy(board);
	CHESS_RenderStateDestroy(render);
	
	ROSE_Quit();
}

#else

#include "rose.h"

int main(void)
{
	ROSE_Init("My Window", 1920, 1080);
	
	while (ROSE_WindowIsOpen()) {
		ROSE_FrameClear(ROSE_COLOR_BLACK);
		ROSE_FrameRender();
	}
	
	ROSE_Quit();
}

#endif

