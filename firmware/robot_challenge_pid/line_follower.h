#ifndef LINE_FOLLOWER_H
#define LINE_FOLLOWER_H

#include <Arduino.h>

void resetPD();
void updateZonaPreviewIdle(unsigned long now);
void prosesIkutiGaris(unsigned long now);
void prosesCariGaris(unsigned long now, unsigned long elapsed);

#endif
