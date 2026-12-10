#ifndef VALUES
#define VALUES

namespace Values{
	// VALORES DAS PEÇAS
	#define VALOR_PEAO 100
	#define VALOR_CAVALO 300
	#define VALOR_BISPO 315
	#define VALOR_TORRE 500
	#define VALOR_DAMA 900
	#define VALOR_REI 10000

	const int pieces_valor[6] =
	{
		VALOR_PEAO, VALOR_CAVALO, VALOR_BISPO, VALOR_TORRE, VALOR_DAMA, VALOR_REI
	};


	// VALORES DAS ESTRUTURAS
	#define EN_PASSANT_SCORE 10
	// Termos de estrutura tunados pelo capi_tuner_adam (mg / eg).
	// Peão isolado: negativo = penalidade, somado por peão.
	#define PEAO_ISOLADO_MG -14
	#define PEAO_ISOLADO_EG -11

	// Torre em coluna semiaberta (sem peão próprio) ou aberta (sem peão nenhum).
	#define COLUNA_SEMI_ABERTA_MG 12
	#define COLUNA_SEMI_ABERTA_EG 13
	#define COLUNA_ABERTA_MG 42
	#define COLUNA_ABERTA_EG 21

	#define BISHOP_PAIR_MG 19
	#define BISHOP_PAIR_EG 61

	#define KS_WEIGHT_C 25
	#define KS_WEIGHT_B 41
	#define KS_WEIGHT_T 29
	#define KS_WEIGHT_D 39
	#define KS_SCALE   256

	#define PHASE_PEAO    0
	#define PHASE_CAVALO  1
	#define PHASE_BISPO   1
	#define PHASE_TORRE   2
	#define PHASE_DAMA    4
	#define PHASE_REI     0
	#define PHASE_MAX    24

	const int mobilidade_cavalo_mg[9] = {
		    6,   12,   11,   15,   20,   19,   19,   17,
		   19
	};
	const int mobilidade_cavalo_eg[9] = {
		  -20,  -62,  -32,  -33,  -23,  -16,  -16,  -15,
		  -21
	};
	const int mobilidade_bispo_mg[14] = {
		  -30,  -20,  -12,   -7,    1,    8,   10,   12,
		   12,   13,   17,   23,   24,   10
	};
	const int mobilidade_bispo_eg[14] = {
		 -111,  -69,  -54,  -45,  -28,  -15,   -7,   -2,
		    1,    7,    5,    9,   -2,   12
	};
	const int mobilidade_torre_mg[15] = {
		  -12,   -3,    7,   12,   12,   21,   20,   26,
		   25,   31,   33,   33,   42,   48,  119
	};
	const int mobilidade_torre_eg[15] = {
		  -94,  -55,  -52,  -41,  -34,  -37,  -31,  -38,
		  -30,  -32,  -32,  -31,  -42,  -46,  -99
	};
	const int mobilidade_dama_mg[28] = {
		 -116, -128, -132, -141, -138, -135, -133, -135,
		 -131, -128, -130, -129, -132, -133, -133, -133,
		 -122, -129, -113, -130, -129,  -96,  -50,   43,
		  -25,  117,   13,   17
	};
	const int mobilidade_dama_eg[28] = {
		 -166,  -40,  -55,   -5,   -1,   -1,   -2,    9,
		    6,   19,   34,   45,   56,   62,   70,   68,
		   58,   64,   51,   68,   56,   22,  -18, -118,
		  -95, -168,   32,   36
	};


	// REDUÇÕES E CONDIÇÕES
	#define REDUCAO_IID /4
	#define PROFUNDIDADE_CONDICAO_IID 5

	#define TAMANHO_JANELA_DE_PESQUISA 20
	#define MAX_ASPIRATION_FAILS 3

	// VALORES PARA ORDENAÇÃO DE LANCES
	#define SCORE_ROQUE        5000000
	#define SCORE_CAPTURAS_D   8000000
	#define SCORE_CONTRALANCE  9000000
	#define SCORE_KILLER_2     9500000
	#define SCORE_KILLER_1    10000000
	#define SCORE_CAPTURAS_V  50000000
	#define PONTUACAO_HASH   100000000

	#define SCORE_PROMO_Q_CAP  (SCORE_CAPTURAS_V + 1000000)
	#define SCORE_PROMO_Q      60000000
	#define SCORE_PROMO_N_CAP  18000000
	#define SCORE_PROMO_N      17000000

	#define LMR_TABLE_DEPTH      128
	#define LMR_TABLE_MOVES      256
	#define LMR_DIVISOR          1.75

	#define EXT_PEAO_FILEIRA     6   // fileira relativa (0-based) que dispara +1 ply de extensão de peão (7ª)

	#define R_NULL_LOW          2
	#define R_NULL_HIGH         3
	#define R_NULL_DEPTH_THRESH 6

	#define FUTILITY_DEPTH_THRESH      6
	#define FUTILITY_MARGIN_PER_PLY    100   // 1 pawn per ply
	#define FUTILITY_MARGIN_FP_EXTRA   50    // FP gets a little extra slack vs RFP

	// ordenação de capturas
	#define SCORE_CAPTURAS_DESVANTAJOSAS SCORE_CAPTURAS_D
	#define SCORE_DE_CAPTURA_VANTAJOSAS SCORE_CAPTURAS_V
	#define CAPTURAS_IGUAIS 0

	const int px[6] = {
		SCORE_DE_CAPTURA_VANTAJOSAS + CAPTURAS_IGUAIS,   //Peão x Peão
		SCORE_DE_CAPTURA_VANTAJOSAS + 20,                //Peão x Cavalo
		SCORE_DE_CAPTURA_VANTAJOSAS + 20, 		         //Peão x Bispo
		SCORE_DE_CAPTURA_VANTAJOSAS + 40,                //Peão x Torre
		SCORE_DE_CAPTURA_VANTAJOSAS + 80, 		         //Peão x Dama
		SCORE_DE_CAPTURA_VANTAJOSAS      		         //Peão x Rei
	};

	const int cx[6] = {
		SCORE_CAPTURAS_DESVANTAJOSAS - 20,               //Cavalo x Peao
		SCORE_DE_CAPTURA_VANTAJOSAS + CAPTURAS_IGUAIS,   //Cavalo x Cavalo
		SCORE_DE_CAPTURA_VANTAJOSAS + CAPTURAS_IGUAIS,   //Cavalo x Bispo
		SCORE_DE_CAPTURA_VANTAJOSAS + 20,                //Cavalo x Torre
		SCORE_DE_CAPTURA_VANTAJOSAS + 60, 	             //Cavalo x Dama
		SCORE_DE_CAPTURA_VANTAJOSAS                      //Cavalo x Rei
	};

	const int bx[6] = {
		SCORE_CAPTURAS_DESVANTAJOSAS - 20,				//Bispo x Peao  
		SCORE_DE_CAPTURA_VANTAJOSAS + CAPTURAS_IGUAIS,  //Bispo x Cavalo
		SCORE_DE_CAPTURA_VANTAJOSAS + CAPTURAS_IGUAIS, 	//Bispo x Bispo
		SCORE_DE_CAPTURA_VANTAJOSAS + 20, 				//Bispo x Torre
		SCORE_DE_CAPTURA_VANTAJOSAS + 60, 				//Bispo x Dama
		SCORE_DE_CAPTURA_VANTAJOSAS						//Bispo x Rei
	};

	const int tx[6] = {
		SCORE_CAPTURAS_DESVANTAJOSAS - 40,				//Torre x Peao
		SCORE_CAPTURAS_DESVANTAJOSAS - 10,				//Torre x Cavalo
		SCORE_CAPTURAS_DESVANTAJOSAS - 10,  			//Torre x Bispo
		SCORE_DE_CAPTURA_VANTAJOSAS + CAPTURAS_IGUAIS, 	//Torre x Torre
		SCORE_DE_CAPTURA_VANTAJOSAS + 40, 				//Torre x Dama
		SCORE_DE_CAPTURA_VANTAJOSAS						//Torre x Rei
	};

	const int dx[6] = {
		SCORE_CAPTURAS_DESVANTAJOSAS - 80,				//Dama x Peao
		SCORE_CAPTURAS_DESVANTAJOSAS - 60,				//Dama x Cavalo
		SCORE_CAPTURAS_DESVANTAJOSAS - 60,				//Dama x Bispo
		SCORE_CAPTURAS_DESVANTAJOSAS - 40,  			//Dama x Torre
		SCORE_DE_CAPTURA_VANTAJOSAS + CAPTURAS_IGUAIS, 	//Dama x Dama
		SCORE_DE_CAPTURA_VANTAJOSAS						//Dama x Rei
	};

	const int rx[6] = {
		SCORE_DE_CAPTURA_VANTAJOSAS + 10, 				//Rei x Peao
		SCORE_DE_CAPTURA_VANTAJOSAS + 30, 				//Rei x Cavalo
		SCORE_DE_CAPTURA_VANTAJOSAS + 30, 				//Rei x Bispo
		SCORE_DE_CAPTURA_VANTAJOSAS + 50, 				//Rei x Torre
		SCORE_DE_CAPTURA_VANTAJOSAS + 90, 				//Rei x Dama
		SCORE_DE_CAPTURA_VANTAJOSAS + CAPTURAS_IGUAIS	//Rei x Rei
	};

	// VALORES PARA PESQUISA
	#define ALPHA_INICIAL -1000000
	#define BETA_INICIAL 1000000

	#define VALOR_XEQUE_MATE_PADRAO -999999
	#define MELHOR_SCORE_INICIAL -1000001

	#define VALOR_EMPATE 0
	#define VALOR_XEQUE_MATE_BRANCAS 999999
	#define VALOR_XEQUE_MATE_PRETAS -999999

	#define VERIFICACAO_DE_LANCES 4095


	// Escudo do rei: peão na 2ª ou 3ª fileira (relativas) da ala onde o rei está.
	// Índice (fileira relativa - 1) * 3 + coluna, com a coluna contada a partir
	// do centro: f/c = 0, g/b = 1, h/a = 2.
	const int escudo_mg[6] = {
		   22,   39,   12,   19,   29,   19
	};
	const int escudo_eg[6] = {
		    6,  -10,  -12,    0,  -13,   -8
	};

	const int peao_score_mg[64] = {
		   82,   82,   82,   82,   82,   82,   82,   82,
		   81,   90,   79,   83,   84,  102,  117,   79,
		   86,   92,   95,  103,  110,   94,  111,   84,
		   82,   94,  102,  122,  121,  113,  104,   67,
		   81,  106,  104,  126,  131,  118,  104,   74,
		  108,  115,  123,  146,  128,  213,  155,  120,
		  299,  237,  252,  321,  224,  122,  117,  133,
		   82,   82,   82,   82,   82,   82,   82,   82
	};
	const int peao_score_eg[64] = {
		   94,   94,   94,   94,   94,   94,   94,   94,
		  129,  115,  105,   99,  111,  106,  105,  112,
		  118,  112,   96,   97,   99,  107,  106,  114,
		  133,  118,  107,   94,  100,  104,  110,  120,
		  149,  133,  105,  100,   96,  104,  119,  133,
		  181,  160,  145,  112,  110,  104,  140,  154,
		  288,  292,  281,  227,  237,  283,  280,  311,
		   94,   94,   94,   94,   94,   94,   94,   94
	};

	const int cavalo_score_mg[64] = {
		  179,  315,  325,  303,  331,  343,  329,  282,
		  308,  282,  323,  346,  349,  345,  324,  329,
		  303,  342,  339,  362,  370,  359,  360,  329,
		  324,  324,  364,  367,  379,  368,  372,  346,
		  337,  346,  379,  381,  375,  407,  374,  378,
		  318,  370,  371,  432,  455,  499,  406,  339,
		  294,  315,  352,  404,  389,  390,  352,  333,
		  134,  139,  263,  330,  457,  249,  353,  290
	};
	const int cavalo_score_eg[64] = {
		  177,  240,  255,  284,  277,  258,  247,  169,
		  223,  282,  241,  272,  262,  258,  253,  272,
		  274,  259,  280,  303,  299,  279,  266,  239,
		  267,  302,  311,  311,  301,  305,  282,  272,
		  278,  283,  304,  312,  319,  307,  287,  273,
		  298,  286,  312,  278,  277,  263,  292,  264,
		  285,  272,  287,  270,  274,  250,  292,  260,
		  227,  309,  290,  261,  164,  290,  293,  195
	};

	const int bispo_score_mg[64] = {
		  319,  371,  361,  357,  370,  358,  338,  387,
		  385,  378,  379,  363,  375,  391,  399,  373,
		  365,  382,  374,  378,  371,  383,  384,  375,
		  372,  375,  375,  394,  392,  370,  370,  386,
		  359,  370,  382,  401,  383,  402,  379,  355,
		  356,  380,  399,  408,  401,  452,  379,  382,
		  345,  328,  360,  339,  360,  335,  366,  338,
		  215,  287,  272,  276,  144,  279,  235,  341
	};
	const int bispo_score_eg[64] = {
		  288,  257,  276,  265,  252,  289,  279,  247,
		  267,  271,  274,  285,  275,  253,  273,  247,
		  277,  291,  291,  295,  300,  295,  275,  274,
		  266,  277,  295,  292,  291,  294,  279,  252,
		  290,  301,  294,  306,  296,  292,  298,  285,
		  317,  301,  287,  276,  292,  274,  308,  285,
		  283,  318,  299,  307,  291,  307,  278,  271,
		  346,  301,  312,  313,  344,  296,  302,  323
	};

	const int torre_score_mg[64] = {
		  484,  473,  487,  491,  499,  503,  472,  472,
		  450,  456,  484,  496,  491,  503,  516,  435,
		  458,  453,  470,  457,  473,  474,  503,  483,
		  456,  440,  445,  486,  477,  489,  500,  467,
		  481,  467,  495,  518,  512,  504,  522,  481,
		  488,  519,  507,  530,  583,  607,  590,  532,
		  498,  473,  541,  559,  588,  603,  452,  547,
		  494,  535,  542,  503,  485,  552,  521,  447
	};
	const int torre_score_eg[64] = {
		  496,  495,  491,  484,  480,  489,  492,  486,
		  451,  479,  466,  461,  470,  462,  451,  454,
		  484,  474,  482,  474,  480,  482,  463,  445,
		  495,  522,  510,  499,  499,  484,  482,  489,
		  504,  506,  496,  492,  495,  488,  477,  489,
		  517,  507,  508,  495,  460,  456,  476,  486,
		  521,  522,  508,  491,  472,  469,  526,  499,
		  512,  514,  518,  519,  532,  508,  528,  544
	};

	const int dama_score_mg[64] = {
		  987,  971,  991,  985,  985,  991,  956,  928,
		  916,  959,  986,  978,  977, 1006, 1020,  966,
		  955,  964,  946,  962,  975,  976,  978,  973,
		  970,  931,  964,  957,  959,  973,  966,  959,
		  943,  923,  934,  935,  954,  974,  980,  972,
		  956,  922,  921,  968,  963,  985,  973,  969,
		  920,  895,  945,  922,  939,  959,  898,  980,
		  836,  879,  969,  990,  911,  986,  990,  986
	};
	const int dama_score_eg[64] = {
		  781,  835,  823,  864,  836,  795,  801,  935,
		  898,  868,  863,  908,  902,  858,  730,  872,
		  904,  899,  948,  904,  923,  910,  923,  908,
		  852,  981,  926,  997,  972,  959,  970,  955,
		  967,  970,  977, 1006, 1017,  950,  935,  928,
		  910,  977,  999,  967,  995,  985,  967,  941,
		  979, 1000,  982,  988,  999,  979, 1038,  988,
		  991,  984,  918,  931,  950,  923,  949,  945
	};

	const int rei_score_mg[64] = {
		  -56,   16,    9,  -37,   29,  -53,   18,    8,
		   -1,   19,  -22,    1,   -5,  -33,    3,    4,
		   35,   17,    4,   -5,   -4,  -58,  -21,  -31,
		  -58,  -82,  -21,   60, -100,  -23,  -63,  -92,
		 -154,   31,  -40,  -48,  -57,  -27,  -54,  -96,
		   29,  -47, -102, -133,  -57,   50,  -33,   72,
		  121,   11,  -34,    4,   29,  -67,  110,  -18,
		   53,   30,   84,   -3,  -60,  -16,   54,   36
	};
	const int rei_score_eg[64] = {
		   15,    8,   17,   28,   -5,   24,   -1,  -45,
		   25,   35,   55,   56,   54,   61,   36,   10,
		    7,   32,   51,   62,   68,   80,   47,   26,
		   13,   67,   71,   58,   93,   78,   67,   47,
		   66,   62,   82,  100,  100,   91,   88,   74,
		   56,   81,  108,  116,   94,   89,  104,   60,
		  -11,   54,   84,   94,   59,  107,  -50,   46,
		  -30,  -15,    7,   50,   50,   32,   26,  -62
	};

	// Peão passado por fileira relativa (0 = 1ª, 7 = 8ª).
	const int peao_passado_mg[8] = {
		    0,    0,   -8,    0,   25,   64,   49,    0
	};
	const int peao_passado_eg[8] = {
		    0,   23,   25,   39,   59,   80,  -13,    0
	};
};

#endif