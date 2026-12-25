/* Helpers shared by game.c and creatures.c; not part of the game's interface. */
#ifndef GAME_INT_H
#define GAME_INT_H

#include "game.h"

void kill(Sprite *s);                 /* ATHideSprite + mark dead */
Fixed random_speed(void);             /* (2..21) * 0x4000, random sign */
int clampi(int v, int lo, int hi);
Sprite *shroom_at(int col, int row);  /* NULL outside the grid */
void spend_shot(Sprite *shot, int consume);
void create_scum_splash(int x, int y);
void create_points(const Sprite *at, int value);
void create_bonus_points(const Sprite *at, int value);
void start_music(void);
void halt_music(void);

/* creatures.c */
void creatures_start_level(void);     /* StartLevel: timers, hidden gecko and scorpion, shield */
void creatures_housekeeping(void);    /* GameHouseKeeping: spawn timers, FleaDescentCheck */
int shot_hit_xtra(Sprite *shot, int consume); /* ShotHitCheck, xtra layer; 1 if something was hit */
void create_yummie(const Sprite *at);
void create_uproot(const Sprite *m);
void create_ricochet(const Sprite *shot);
void create_flak(const Sprite *at);
void collect_yummie(Sprite *y);       /* the player touched a 'yumy' */
void creatures_after_shooter(void);   /* StartLevel: the shield, if still on */
void creatures_descent(void);
void cheat_key(uint8_t c);           /* DoKey while paused: the cheat codes */         /* FleaDescentCheck */

#endif
