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
	#define PEAO_ISOLADO_MG -17
	#define PEAO_ISOLADO_EG -12

	// Torre em coluna semiaberta (sem peão próprio) ou aberta (sem peão nenhum).
	#define COLUNA_SEMI_ABERTA_MG 15
	#define COLUNA_SEMI_ABERTA_EG 15
	#define COLUNA_ABERTA_MG 46
	#define COLUNA_ABERTA_EG 38

	#define BISHOP_PAIR_MG 9
	#define BISHOP_PAIR_EG 80

	#define KS_WEIGHT_C 34
	#define KS_WEIGHT_B 45
	#define KS_WEIGHT_T 35
	#define KS_WEIGHT_D 42
	#define KS_SCALE   256

	#define PHASE_PEAO    0
	#define PHASE_CAVALO  1
	#define PHASE_BISPO   1
	#define PHASE_TORRE   2
	#define PHASE_DAMA    4
	#define PHASE_REI     0
	#define PHASE_MAX    24

	const int mobilidade_cavalo_mg[9] = {
		 -131, -114, -110, -103,  -97,  -97,  -98, -101,
		 -103
	};
	const int mobilidade_cavalo_eg[9] = {
		 -105,  -43,  -50,  -49,  -35,  -27,  -31,  -33,
		  -41
	};
	const int mobilidade_bispo_mg[14] = {
		 -172, -164, -152, -146, -136, -127, -127, -125,
		 -124, -125, -124, -106,  -86, -103
	};
	const int mobilidade_bispo_eg[14] = {
		 -145,  -94,  -78,  -69,  -52,  -40,  -30,  -20,
		  -19,  -12,  -10,  -10,  -35,  -19
	};
	const int mobilidade_torre_mg[15] = {
		 -151, -139, -129, -122, -123, -111, -112, -107,
		 -104,  -98,  -96, -100,  -83,  -95,    7
	};
	const int mobilidade_torre_eg[15] = {
		 -132,  -92,  -84,  -73,  -63,  -70,  -63,  -71,
		  -67,  -68,  -73,  -70,  -95,  -94, -168
	};
	const int mobilidade_dama_mg[28] = {
		 -288, -304, -307, -320, -318, -314, -312, -313,
		 -309, -308, -309, -309, -314, -310, -312, -311,
		 -295, -303, -294, -314, -296, -222, -234, -156,
		 -163,  -67,   13,   17
	};
	const int mobilidade_dama_eg[28] = {
		 -327, -224, -266, -207, -185, -206, -199, -204,
		 -203, -191, -169, -159, -145, -149, -136, -148,
		 -169, -157, -165, -148, -180, -257, -243, -330,
		 -321, -414,   32,   36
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
		   26,   47,   15,   20,   33,   20
	};
	const int escudo_eg[6] = {
		   10,   -3,  -14,    5,  -10,   -3
	};

	const int peao_score_mg[64] = {
		   82,   82,   82,   82,   82,   82,   82,   82,
		   87,  102,   81,   82,   83,  107,  130,   85,
		   99,  104,  103,  105,  116,   96,  124,   94,
		   91,  104,  110,  135,  132,  120,  113,   68,
		   91,  123,  113,  134,  147,  129,  114,   79,
		  119,  112,  116,  142,  115,  201,  153,  142,
		  363,  222,  263,  339,  253,  113,   68,  167,
		   82,   82,   82,   82,   82,   82,   82,   82
	};
	const int peao_score_eg[64] = {
		   94,   94,   94,   94,   94,   94,   94,   94,
		  157,  138,  122,  112,  125,  129,  127,  138,
		  141,  128,  112,  111,  113,  126,  123,  133,
		  156,  142,  131,  108,  115,  123,  134,  144,
		  177,  155,  122,  126,  119,  125,  140,  160,
		  223,  197,  190,  158,  157,  143,  170,  186,
		  306,  323,  296,  258,  240,  281,  314,  309,
		   94,   94,   94,   94,   94,   94,   94,   94
	};

	const int cavalo_score_mg[64] = {
		  111,  242,  252,  220,  258,  278,  262,  246,
		  235,  184,  248,  275,  278,  274,  260,  261,
		  228,  274,  272,  294,  301,  292,  293,  260,
		  251,  229,  299,  295,  305,  302,  301,  276,
		  269,  280,  311,  318,  314,  342,  308,  320,
		  238,  295,  282,  302,  358,  342,  349,  269,
		  218,  238,  308,  257,  266,  345,  260,  272,
		  136,  235,  132,  122,  305,  221,  335,  312
	};
	const int cavalo_score_eg[64] = {
		   44,  220,  200,  254,  241,  212,  221,   26,
		  154,  259,  197,  253,  240,  225,  204,  249,
		  240,  227,  272,  299,  291,  272,  236,  209,
		  236,  301,  317,  315,  296,  304,  264,  253,
		  252,  268,  308,  313,  323,  306,  276,  246,
		  286,  280,  326,  317,  292,  304,  270,  227,
		  252,  251,  261,  305,  291,  227,  278,  214,
		  335,  319,  351,  311,  209,  298,  326,  284
	};

	const int bispo_score_mg[64] = {
		  280,  332,  324,  303,  337,  321,  286,  355,
		  361,  343,  343,  323,  338,  356,  367,  347,
		  327,  347,  339,  342,  332,  342,  349,  338,
		  338,  318,  339,  350,  333,  336,  316,  360,
		  318,  331,  333,  351,  332,  341,  341,  321,
		  307,  341,  270,  344,  316,  229,  334,  334,
		  286,  280,  321,  276,  266,  286,  281,  276,
		  252,  271,  205,  101,  109,  138,  222,  441
	};
	const int bispo_score_eg[64] = {
		  204,  193,  250,  236,  202,  273,  252,  182,
		  225,  245,  256,  268,  259,  233,  254,  207,
		  252,  279,  279,  286,  296,  285,  259,  240,
		  239,  264,  288,  286,  286,  280,  262,  206,
		  262,  299,  293,  307,  295,  291,  290,  267,
		  308,  296,  309,  288,  308,  345,  312,  287,
		  252,  308,  285,  294,  312,  307,  301,  250,
		  343,  316,  310,  351,  323,  312,  324,  327
	};

	const int torre_score_mg[64] = {
		  431,  417,  433,  435,  446,  454,  405,  410,
		  374,  390,  424,  446,  427,  453,  471,  341,
		  390,  392,  407,  386,  411,  407,  445,  426,
		  398,  346,  372,  421,  410,  431,  443,  404,
		  429,  405,  447,  448,  452,  450,  475,  415,
		  430,  463,  447,  486,  525,  530,  527,  478,
		  460,  417,  477,  482,  526,  506,  376,  481,
		  406,  420,  462,  294,  251,  343,  456,  439
	};
	const int torre_score_eg[64] = {
		  454,  452,  445,  441,  436,  445,  453,  441,
		  363,  425,  403,  394,  418,  401,  357,  399,
		  445,  419,  423,  428,  424,  434,  411,  381,
		  440,  510,  478,  461,  462,  437,  429,  426,
		  461,  469,  456,  453,  458,  449,  424,  451,
		  479,  472,  475,  454,  427,  428,  440,  440,
		  475,  477,  490,  477,  449,  449,  502,  469,
		  511,  519,  487,  546,  571,  528,  493,  518
	};

	const int dama_score_mg[64] = {
		  858,  854,  882,  873,  872,  878,  825,  802,
		  804,  841,  875,  866,  865,  898,  913,  860,
		  838,  852,  825,  846,  859,  865,  863,  851,
		  861,  817,  849,  837,  830,  860,  843,  837,
		  823,  798,  818,  793,  829,  855,  869,  862,
		  840,  802,  762,  819,  808,  814,  835,  852,
		  800,  751,  806,  781,  797,  819,  790,  878,
		  803,  885,  898,  859,  877, 1007, 1053,  941
	};
	const int dama_score_eg[64] = {
		  613,  662,  629,  693,  647,  549,  672,  777,
		  677,  685,  692,  748,  735,  677,  546,  653,
		  711,  738,  804,  743,  766,  740,  775,  751,
		  652,  838,  787,  888,  856,  825,  858,  809,
		  815,  830,  846,  911,  920,  818,  777,  754,
		  742,  842,  969,  892,  914,  930,  886,  788,
		  822,  911,  906,  910,  937,  870, 1001,  881,
		  707,  669,  696,  678,  619,  620,  548,  652
	};

	const int rei_score_mg[64] = {
		  -43,   24,   17,  -32,   42,  -57,   23,    5,
		   16,   37,  -22,   -4,   -2,  -28,   12,   -3,
		   46,    2,  -28,  -24,  -21,  -73,  -15,  -47,
		   39,  -94,   -2,   77, -105,  -21,  -73,  -82,
		 -117,  -79,  -44,  -95,  -25,  -15,  -57, -107,
		   53,  -65, -137,  -80,   11,   73, -103,    4,
		   62,  -25,   49,  -64,  -69,  -92,   99,  -53,
		   50,   93,   32, -126, -172,  -97,  -25,   33
	};
	const int rei_score_eg[64] = {
		  -76,  -45,  -21,  -12,  -47,  -21,  -42, -100,
		  -45,  -13,   21,   38,   35,   27,   -2,  -32,
		  -47,    6,   33,   45,   56,   59,    8,  -20,
		  -70,   37,   53,   34,   74,   56,   38,  -17,
		    3,   58,   56,   76,   83,   70,   71,   28,
		   40,   68,   78,   59,   82,   87,  113,   50,
		   -4,    9,   35,  120,   72,  118,   20,   14,
		    1,   -4,   44,  110,  103,   80,   62,    6
	};

	// Peão passado por fileira relativa (0 = 1ª, 7 = 8ª).
	const int peao_passado_mg[8] = {
		    0,  -16,  -25,  -10,   24,   81,   64,    0
	};
	const int peao_passado_eg[8] = {
		    0,   37,   34,   44,   59,   69,    0,    0
	};
};

#endif