#ifndef STORAGE_NVS_H
#define STORAGE_NVS_H

#include <Arduino.h>

void initStorageNVS();
void simpanKalibrasiNVS();
void simpanSemuaKeFlash();
void muatSemuaDariFlash();
void resetKeDefaultV41();

// Manajemen Profil A / B / C di NVS terpisah
bool profilAda(char slot);
bool profilRingkasan(char slot, float &pw, float &kp, float &kd);
void simpanProfil(char slot);
void muatProfil(char slot);
void hapusProfil(char slot);

#endif
