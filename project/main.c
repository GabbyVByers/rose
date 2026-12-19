
/*
 *   Source [main.c]
 */

#include "rose.h"
#include <limits.h>

static constexpr unsigned CHESS_BOARD_SIZE          = 256u;
static constexpr unsigned CHESS_SQUARES_PER_BOARD   = 64u;
static constexpr unsigned CHESS_PIECE_COUNT         = 12u;

static constexpr uint8_t CHESS_WHITE_KING           = 0b00001001;
static constexpr uint8_t CHESS_WHITE_QUEEN          = 0b00001010;
static constexpr uint8_t CHESS_WHITE_BISHOP         = 0b00001011;
static constexpr uint8_t CHESS_WHITE_HORSE          = 0b00001100;
static constexpr uint8_t CHESS_WHITE_ROOK           = 0b00001101;
static constexpr uint8_t CHESS_WHITE_PAWN           = 0b00001110;
static constexpr uint8_t CHESS_BLACK_KING           = 0b00000001;
static constexpr uint8_t CHESS_BLACK_QUEEN          = 0b00000010;
static constexpr uint8_t CHESS_BLACK_BISHOP         = 0b00000011;
static constexpr uint8_t CHESS_BLACK_HORSE          = 0b00000100;
static constexpr uint8_t CHESS_BLACK_ROOK           = 0b00000101;
static constexpr uint8_t CHESS_BLACK_PAWN           = 0b00000110;

#define CHESS_MASK_TYPE(x)      (x & 0b00001111)
#define CHESS_MASK_COLOR(x)     (x & 0b00001000)
#define CHESS_MASK_HAS_MOVED(x) (x & 0b00010000)

enum : unsigned {
	CHESS_INDEX_WHITE_KING,
	CHESS_INDEX_WHITE_QUEEN,
	CHESS_INDEX_WHITE_BISHOP,
	CHESS_INDEX_WHITE_HORSE,
	CHESS_INDEX_WHITE_ROOK,
	CHESS_INDEX_WHITE_PAWN,
	CHESS_INDEX_BLACK_KING,
	CHESS_INDEX_BLACK_QUEEN,
	CHESS_INDEX_BLACK_BISHOP,
	CHESS_INDEX_BLACK_HORSE,
	CHESS_INDEX_BLACK_ROOK,
	CHESS_INDEX_BLACK_PAWN,
};

static unsigned CHESS_SpriteIndex(const uint8_t piece)
{
	const uint8_t type = CHESS_MASK_TYPE(piece);
	
	switch (type) {
		case (CHESS_WHITE_KING):   { return CHESS_INDEX_WHITE_KING;   } break;
		case (CHESS_WHITE_QUEEN):  { return CHESS_INDEX_WHITE_QUEEN;  } break;
		case (CHESS_WHITE_BISHOP): { return CHESS_INDEX_WHITE_BISHOP; } break;
		case (CHESS_WHITE_HORSE):  { return CHESS_INDEX_WHITE_HORSE;  } break;
		case (CHESS_WHITE_ROOK):   { return CHESS_INDEX_WHITE_ROOK;   } break;
		case (CHESS_WHITE_PAWN):   { return CHESS_INDEX_WHITE_PAWN;   } break;
		case (CHESS_BLACK_KING):   { return CHESS_INDEX_BLACK_KING;   } break;
		case (CHESS_BLACK_QUEEN):  { return CHESS_INDEX_BLACK_QUEEN;  } break;
		case (CHESS_BLACK_BISHOP): { return CHESS_INDEX_BLACK_BISHOP; } break;
		case (CHESS_BLACK_HORSE):  { return CHESS_INDEX_BLACK_HORSE;  } break;
		case (CHESS_BLACK_ROOK):   { return CHESS_INDEX_BLACK_ROOK;   } break;
		case (CHESS_BLACK_PAWN):   { return CHESS_INDEX_BLACK_PAWN;   } break;
		default: return UINT_MAX;
	}
}

typedef struct CHESS_RenderState {
	ROSE_Sprite* chessboard;
	ROSE_Sprite* chessmen[CHESS_PIECE_COUNT];
} CHESS_RenderState;

typedef struct CHESS_BoardState {
	uint8_t pieces[CHESS_SQUARES_PER_BOARD];
} CHESS_BoardState;

static CHESS_BoardState CHESS_BoardStateInit(void)
{
	return (CHESS_BoardState) {{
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
	}};
}

static CHESS_RenderState CHESS_RenderStateInit(void)
{
	ROSE_Image* ichessboard = ROSE_ImageLoadPNG("assets/textures/chessboard/chessboard.png");
	ROSE_Image* iwking      = ROSE_ImageLoadPNG("assets/textures/chessmen/wking.png");
	ROSE_Image* iwqueen     = ROSE_ImageLoadPNG("assets/textures/chessmen/wqueen.png");
	ROSE_Image* iwbishop    = ROSE_ImageLoadPNG("assets/textures/chessmen/wbishop.png");
	ROSE_Image* iwhorse     = ROSE_ImageLoadPNG("assets/textures/chessmen/whorse.png");
	ROSE_Image* iwrook      = ROSE_ImageLoadPNG("assets/textures/chessmen/wrook.png");
	ROSE_Image* iwpawn      = ROSE_ImageLoadPNG("assets/textures/chessmen/wpawn.png");
	ROSE_Image* ibking      = ROSE_ImageLoadPNG("assets/textures/chessmen/bking.png");
	ROSE_Image* ibqueen     = ROSE_ImageLoadPNG("assets/textures/chessmen/bqueen.png");
	ROSE_Image* ibbishop    = ROSE_ImageLoadPNG("assets/textures/chessmen/bbishop.png");
	ROSE_Image* ibhorse     = ROSE_ImageLoadPNG("assets/textures/chessmen/bhorse.png");
	ROSE_Image* ibrook      = ROSE_ImageLoadPNG("assets/textures/chessmen/brook.png");
	ROSE_Image* ibpawn      = ROSE_ImageLoadPNG("assets/textures/chessmen/bpawn.png");
	
	ROSE_Sprite* chessboard = ROSE_SpriteCreate(ichessboard);
	ROSE_Sprite* wking      = ROSE_SpriteCreate(iwking);
	ROSE_Sprite* wqueen     = ROSE_SpriteCreate(iwqueen);
	ROSE_Sprite* wbishop    = ROSE_SpriteCreate(iwbishop);
	ROSE_Sprite* whorse     = ROSE_SpriteCreate(iwhorse);
	ROSE_Sprite* wrook      = ROSE_SpriteCreate(iwrook);
	ROSE_Sprite* wpawn      = ROSE_SpriteCreate(iwpawn);
	ROSE_Sprite* bking      = ROSE_SpriteCreate(ibking);
	ROSE_Sprite* bqueen     = ROSE_SpriteCreate(ibqueen);
	ROSE_Sprite* bbishop    = ROSE_SpriteCreate(ibbishop);
	ROSE_Sprite* bhorse     = ROSE_SpriteCreate(ibhorse);
	ROSE_Sprite* brook      = ROSE_SpriteCreate(ibrook);
	ROSE_Sprite* bpawn      = ROSE_SpriteCreate(ibpawn);
	
	ROSE_ImageDestroy(ichessboard);
	ROSE_ImageDestroy(iwking);
	ROSE_ImageDestroy(iwqueen);
	ROSE_ImageDestroy(iwbishop);
	ROSE_ImageDestroy(iwhorse);
	ROSE_ImageDestroy(iwrook);
	ROSE_ImageDestroy(iwpawn);
	ROSE_ImageDestroy(ibking);
	ROSE_ImageDestroy(ibqueen);
	ROSE_ImageDestroy(ibbishop);
	ROSE_ImageDestroy(ibhorse);
	ROSE_ImageDestroy(ibrook);
	ROSE_ImageDestroy(ibpawn);
	
	return (CHESS_RenderState) {
		.chessboard = chessboard,
		.chessmen = {
			[CHESS_INDEX_WHITE_KING]   = wking,
			[CHESS_INDEX_WHITE_QUEEN]  = wqueen,
			[CHESS_INDEX_WHITE_BISHOP] = wbishop,
			[CHESS_INDEX_WHITE_HORSE]  = whorse,
			[CHESS_INDEX_WHITE_ROOK]   = wrook,
			[CHESS_INDEX_WHITE_PAWN]   = wpawn,
			[CHESS_INDEX_BLACK_KING]   = bking,
			[CHESS_INDEX_BLACK_QUEEN]  = bqueen,
			[CHESS_INDEX_BLACK_BISHOP] = bbishop,
			[CHESS_INDEX_BLACK_HORSE]  = bhorse,
			[CHESS_INDEX_BLACK_ROOK]   = brook,
			[CHESS_INDEX_BLACK_PAWN]   = bpawn,
		},
	};
}

static void CHESS_RenderStateUninit(const CHESS_RenderState* render)
{
	ROSE_SpriteDestroy(render->chessboard);
	ROSE_SpriteDestroy(render->chessmen[CHESS_INDEX_WHITE_KING]);
	ROSE_SpriteDestroy(render->chessmen[CHESS_INDEX_WHITE_QUEEN]);
	ROSE_SpriteDestroy(render->chessmen[CHESS_INDEX_WHITE_BISHOP]);
	ROSE_SpriteDestroy(render->chessmen[CHESS_INDEX_WHITE_HORSE]);
	ROSE_SpriteDestroy(render->chessmen[CHESS_INDEX_WHITE_ROOK]);
	ROSE_SpriteDestroy(render->chessmen[CHESS_INDEX_WHITE_PAWN]);
	ROSE_SpriteDestroy(render->chessmen[CHESS_INDEX_BLACK_KING]);
	ROSE_SpriteDestroy(render->chessmen[CHESS_INDEX_BLACK_QUEEN]);
	ROSE_SpriteDestroy(render->chessmen[CHESS_INDEX_BLACK_BISHOP]);
	ROSE_SpriteDestroy(render->chessmen[CHESS_INDEX_BLACK_HORSE]);
	ROSE_SpriteDestroy(render->chessmen[CHESS_INDEX_BLACK_ROOK]);
	ROSE_SpriteDestroy(render->chessmen[CHESS_INDEX_BLACK_PAWN]);
}

static void CHESS_RenderBoard(CHESS_RenderState* render, CHESS_BoardState* board)
{
	
}

int main(void)
{
	ROSE_Init("Chess Engine", 500, 500);
	
	CHESS_BoardState board = CHESS_BoardStateInit();
	CHESS_RenderState render = CHESS_RenderStateInit();
	
	while (ROSE_WindowIsOpen()) {
		ROSE_FrameClear(ROSE_COLOR_BLUE);
		ROSE_FrameRender();
	}
	
	CHESS_RenderStateUninit(&render);
	ROSE_Quit();
}

