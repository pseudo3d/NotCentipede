/* The screens around the game: the intro, the title screen with its buttons
 * and hall of fame, the game-over sequence and the dialogs (high-score
 * entry, clear scores). Ported from ApeironIntro, UpdateTitleScreen,
 * TitleClick, DoKey, GameOver, EnterHighScore and ClearScores.
 */
#ifndef SCREENS_H
#define SCREENS_H

enum { TITLE_PLAY, TITLE_QUIT };

int screens_init(void);
void screens_free(void);
/* 1 once the window has been closed. */
int screens_quit(void);

/* ApeironIntro: the Ambrosia logo, then the Apeiron logo with its palette
 * cycling. A click skips it. */
void screens_intro(void);
/* The title screen; returns when the player starts a game or quits. */
int screens_title(void);
/* NewGame's screen work: the fade out, the side panel, a new game and the
 * fade into the game palette. */
void screens_begin_game(void);
/* GameOver: the game-over animation, the high-score entry, and the way
 * back to the title screen. */
void screens_game_over(void);

/* Port testing aid: draws one screen (title, clear, entry, gameover, intro,
 * logo) and saves it as a PPM. Returns 0 on success. */
int screens_snapshot(const char *which, const char *path);
/* Port testing aid: save the screen after the screens have presented this
 * many frames, then quit. */
void screens_snapshot_after(int presents, const char *path);

#endif
