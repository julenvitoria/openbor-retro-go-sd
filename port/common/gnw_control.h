/* The console's buttons for the engine (gnw_control.c). */
#ifndef GNW_CONTROL_H
#define GNW_CONTROL_H
#include <stdint.h>
#include <stdbool.h>

#define GNW_ACTIONS 12                  /* savedata.keys[player]: SDID_MOVEUP..SDID_SCREENSHOT */

/* the buttons held now, a bit for each GNW_KEY_*: once a frame, from the platform */
void gnw_buttons(uint32_t held);

/* true on the Mario console, which has no START and no SELECT (the platform's) */
bool gnw_is_mario(void);

/* player 1's buttons for each action: the console's layout, and that same
   layout in place of what a settings file of v0.1.5 or older has */
void gnw_default_keys(int *keys);
void gnw_upgrade_keys(int *keys);

/* those in use (openbor.c), and to take them after a change */
int *gnw_keys(void);
void apply_controls();
#endif
