/*
 * The engine's control layer on the console's buttons (sdl/control.c on a
 * PC), shared by the core and the PC runner: each reads its buttons its own
 * way and hands them to gnw_buttons() once a frame.
 */
#include <string.h>
#include "gnwport.h"
#include "types.h"
#include "control.h"
#include "gnw_control.h"

static uint32_t held;
static uint32_t seen, pressed;          /* the engine's last look at them; what went down since the controls screen asked */

void gnw_buttons(uint32_t now) { held = now; }

/* By the name printed on the console. NONE is what the controls screen shows
   while it waits for the action's new button. */
static const char *const keynames[GNW_KEY_COUNT] = {
    [GNW_KEY_NONE] = "Press button",
    [GNW_KEY_UP] = "Up", [GNW_KEY_DOWN] = "Down", [GNW_KEY_LEFT] = "Left", [GNW_KEY_RIGHT] = "Right",
    [GNW_KEY_A] = "A", [GNW_KEY_B] = "B",
    [GNW_KEY_GAME] = "Game", [GNW_KEY_TIME] = "Time",
    [GNW_KEY_START] = "Start", [GNW_KEY_SELECT] = "Select",
    [GNW_KEY_NOBUTTON] = "None",
};

void control_exit(void) { }
void control_init(int joy_enable) { (void)joy_enable; }
int control_usejoy(int enable) { (void)enable; return 0; }
int control_getjoyenabled(void) { return 0; }
void control_rumble(int port, int msec) { (void)port; (void)msec; }

void control_setkey(s_playercontrols *pcontrols, unsigned int flag, int key)
{
    if (!pcontrols) return;
    for (int k = 0; k < 32; k++)
        if (flag & (1u << k)) pcontrols->settings[k] = key;
}

/* The controls screen asks every frame which button to use. Only one that
   went down since it last asked: the one that chose the line is still held,
   and used to be taken as the answer. Noted by control_update(), so that the
   engine has that press behind it and does not choose the line again. */
int control_scankey(void)
{
    uint32_t p = pressed;
    pressed = 0;
    for (int k = 1; k < GNW_KEY_COUNT; k++)
        if (p & (1u << k)) return k;
    return 0;
}
int keyboard_getlastkey(void) { return control_scankey(); }

char *control_getkeyname(unsigned int keycode)
{
    return (char *)(keycode < GNW_KEY_COUNT && keynames[keycode] ? keynames[keycode] : "?");
}

void control_update(s_playercontrols **playercontrols, int numplayers)
{
    pressed |= held & ~seen;
    seen = held;
    for (int p = 0; p < numplayers; p++) {
        s_playercontrols *pc = playercontrols[p];
        uint32_t flags = 0;
        if (!pc) continue;
        if (p == 0)
            for (int k = 0; k < 32; k++) {
                int key = pc->settings[k];
                if (key > 0 && key < GNW_KEY_COUNT && (held & (1u << key))) flags |= 1u << k;
            }
        pc->newkeyflags = flags & ~pc->keyflags;
        pc->keyflags = flags;
    }
}

/* ------------------------------------------------------------- the layout

   In the order of SDID_*: the pad, attacks 1 to 4, jump, special, start,
   screenshot (there is none here). */
static const uint8_t layout[2][GNW_ACTIONS] = {
    { GNW_KEY_UP, GNW_KEY_DOWN, GNW_KEY_LEFT, GNW_KEY_RIGHT,
      GNW_KEY_B, GNW_KEY_SELECT, GNW_KEY_TIME, GNW_KEY_NOBUTTON,
      GNW_KEY_A, GNW_KEY_START, GNW_KEY_GAME, GNW_KEY_NOBUTTON },
    /* Mario: no START, no SELECT. The special goes to TIME, every game has
       one; attacks 2 and 3, which few games need, are left without a button. */
    { GNW_KEY_UP, GNW_KEY_DOWN, GNW_KEY_LEFT, GNW_KEY_RIGHT,
      GNW_KEY_B, GNW_KEY_NOBUTTON, GNW_KEY_NOBUTTON, GNW_KEY_NOBUTTON,
      GNW_KEY_A, GNW_KEY_TIME, GNW_KEY_GAME, GNW_KEY_NOBUTTON },
};

void gnw_default_keys(int *keys)
{
    const uint8_t *l = layout[gnw_is_mario()];
    for (int i = 0; i < GNW_ACTIONS; i++) keys[i] = l[i];
}

/* v0.1.5 and older kept other numbers for four of the buttons (7 START, 8
   SELECT, 9 GAME, 11 TIME; 10, 12 and 13 were none), and some of those are in
   every file they wrote. All of them change to today's layout, also one whose
   buttons somebody had set: that is done again, once, in the new names. */
void gnw_upgrade_keys(int *keys)
{
    for (int i = 0; i < GNW_ACTIONS; i++)
        if (keys[i] >= 7 && keys[i] <= 13) { gnw_default_keys(keys); return; }
}
