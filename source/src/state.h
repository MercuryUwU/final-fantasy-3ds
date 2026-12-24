#pragma once
/* Save states: a copy of everything the game's code keeps in memory.  They
 * load in any build with the same game code (see move_pointers); the game's own saves (inn,
 * tent) are in ff1.sav and carry over between versions. */
enum { STATE_OK, STATE_NONE, STATE_OTHER_BUILD, STATE_ERROR };
int State_Save(const char* path);
int State_Load(const char* path);
int State_Check(const char* path);     /* STATE_OK when it can be loaded */
