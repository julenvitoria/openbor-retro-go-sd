/* Game & Watch / headless platform header: replaces sdl/sdlport.h. */
#ifndef GNWPORT_H
#define GNWPORT_H

#include <stdlib.h>
#include <stdarg.h>
#include <stddef.h>
#include <string.h>
#include "globals.h"

#define stricmp  strcasecmp
#define strnicmp strncasecmp

#define paksDir "Paks"

/* The buttons, by the name printed on the console. A game's settings file
   keeps these numbers (savedata.keys): 7 to 13 were v0.1.5's for the buttons
   other than the pad, A and B, and are not used again (gnw_control.c turns
   the old files into these). START and SELECT are on the Zelda console only. */
enum {
	GNW_KEY_NONE = 0,
	GNW_KEY_UP = 1, GNW_KEY_DOWN, GNW_KEY_LEFT, GNW_KEY_RIGHT,
	GNW_KEY_A, GNW_KEY_B,
	GNW_KEY_GAME = 14, GNW_KEY_TIME, GNW_KEY_START, GNW_KEY_SELECT,
	GNW_KEY_NOBUTTON,	/* an action no button does */
	GNW_KEY_COUNT
};

void borExit(int reset);
void openborMain(int argc, char **argv);

extern char packfile[128];
extern char savesDir[128];
extern char logsDir[128];
extern char screenShotsDir[128];

#endif
