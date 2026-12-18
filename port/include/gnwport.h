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

/* Platform key codes (control.c keeps 1 + 32*n for joysticks; stay below). */
enum {
	GNW_KEY_NONE = 0,
	GNW_KEY_UP = 1, GNW_KEY_DOWN, GNW_KEY_LEFT, GNW_KEY_RIGHT,
	GNW_KEY_A, GNW_KEY_B, GNW_KEY_X, GNW_KEY_Y,
	GNW_KEY_START, GNW_KEY_SELECT, GNW_KEY_GAME, GNW_KEY_TIME,
	GNW_KEY_SHOT, GNW_KEY_COUNT
};

void borExit(int reset);
void openborMain(int argc, char **argv);

extern char packfile[128];
extern char savesDir[128];
extern char logsDir[128];
extern char screenShotsDir[128];

#endif
