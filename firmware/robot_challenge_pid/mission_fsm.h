#ifndef MISSION_FSM_H
#define MISSION_FSM_H

#include <Arduino.h>
#include "robot_state.h"

void pindahState(StateMisi next, unsigned long now);
void resetMisiPenuh();
void jalankanMisi(unsigned long now);

#endif
