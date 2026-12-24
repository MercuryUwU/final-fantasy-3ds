/* First object of game.o (see Makefile): the start of all the game's memory. */
char ff_data_begin[8] __attribute__((aligned(8))) = "FFDATA0";
char ff_bss_begin[8] __attribute__((aligned(8)));
