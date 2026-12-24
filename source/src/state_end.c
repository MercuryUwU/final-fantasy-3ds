/* Last object of game.o (see Makefile): the end of all the game's memory. */
char ff_data_end[8] __attribute__((aligned(8))) = "FFDATA1";
char ff_bss_end[8] __attribute__((aligned(8)));
