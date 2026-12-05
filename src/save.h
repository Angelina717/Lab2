#ifndef SAVE_H
#define SAVE_H

#include "common.h"

int save_player(const Player* p, const char* filename);
int load_player(Player* p, const char* filename);

#endif
