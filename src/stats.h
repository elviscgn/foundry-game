// Everything the ranking can count for each of the 48 countries. One column of its table each.
#pragma once
#include "game.h"
enum { ST_EACH, ST_GDP, ST_SELLS, ST_BUYS, ST_LEFT, ST_STATE, ST_ARMS, ST_PEOPLE, ST_SKILL, ST_POWER, ST_WARS, ST_MEN, ST_MAKES, STATS = ST_MAKES + GOODS }; // dollars first, up to ST_ARMS. From ST_MAKES on: items of each good made in a day
void stats_all(const State *, int each, float has[STATS][NATIONS]);    // each: for one person, and goods and soldiers for a thousand
int stats_war(const State *, int country);                            // who it fights, 0 is you, -1: nobody
double stats_soldiers(const Nation *, double people);
