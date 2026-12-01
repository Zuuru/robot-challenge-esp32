#ifndef MOTOR_DRIVER_H
#define MOTOR_DRIVER_H

#include <Arduino.h>

void initMotorDriver();
void hitungTrim();
float minPwmKiri();
float minPwmKanan();

void setMotor(int kiri, int kanan);
void remR();
void stopR();

void terapkan(float s, float power);
void terapkan(float s);
void jalanLurus();
void putarTikung(int arah);
void putarTempat(int arah);
unsigned long msSudut(float derajat, int arah);

void setMotorWallHalus(int targetKiri, int targetKanan, float maxStep = 14.0f);

#endif
